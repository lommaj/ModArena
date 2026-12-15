import { readFile } from 'node:fs/promises'
import { problems, characterProblems } from '../src/config.js'
import { studyProblems } from '../src/study.js'
const file = process.argv[2] || 'public/mods/foundry.json'
const chase=process.argv[3]==='--chase'
let errors,report
try {
  const data=JSON.parse(await readFile(file,'utf8'))
  const loadProfile=async id=>{
    const profile=new URL('../public/characters/'+id+'.json',import.meta.url)
    return JSON.parse(await readFile(profile,'utf8'))
  }
  if(data?.kind==='character')errors=characterProblems(data)
  else if(data?.kind==='study')errors=studyProblems(data)
  else {
    errors=problems(data)
    if(data?.squad && !errors.some(e=>e.field==='squad')) {
      for(const [i,id] of data.squad.entries()) {
        const field='squad['+i+']'
        try {
          const character=await loadProfile(id)
          for(const e of characterProblems(character))
            errors.push({field:field+'.'+e.field,message:id+' — '+e.message})
        } catch {
          errors.push({field,message:'Could not read character profile '+id+'.json'})
        }
      }
    }
  }
  if(chase && !errors.length) {
    const {checkChase}=await import('./check-chase.js')
    report=await checkChase(data,loadProfile,errors)
  }
}
catch (e) { errors = [{field:'file',message:e.message}] }
console.log(JSON.stringify({file,valid:!errors.length,errors,chase:report},null,2))
process.exitCode = errors.length ? 1 : 0
