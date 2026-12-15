import { readFile,writeFile,unlink } from 'node:fs/promises'
import { parseArgs } from 'node:util'
import { characterProblems } from '../src/config.js'
import { parseCharacter } from '../src/glb.js'
import { retarget } from '../src/retarget.js'

const usage='tools/qf import-character <input.glb> <id> [--name "Display name"] [--map bones.json] [--check]'
async function run() {
  const {values,positionals}=parseArgs({allowPositionals:true,options:{
    check:{type:'boolean'},name:{type:'string'},map:{type:'string'}
  }})
  const [file,id]=positionals
  if(positionals.length!==2 || !/^[a-z0-9_-]{1,30}$/i.test(id))throw Error(usage)
  const soldier={
    name:values.name??(id[0].toUpperCase()+id.slice(1)),kit:'imported',model:id+'.glb',
    shell:'#635f47',undersuit:'#323839',accent:'#ed501d',visor:'#c36721'
  }
  if(values.map)soldier.bones=JSON.parse(await readFile(values.map,'utf8'))
  const profile={version:1,kind:'character',soldier}
  const errors=characterProblems(profile)
  if(errors.length)return {valid:false,errors}
  const bytes=await readFile(file)
  const meshes=await parseCharacter(bytes.buffer.slice(bytes.byteOffset,bytes.byteOffset+bytes.byteLength),{geometryOnly:true})
  const {report}=retarget(meshes,soldier)
  const result={valid:true,id,installed:false,...report}
  if(!values.check) {
    const model=new URL('../public/models/'+soldier.model,import.meta.url)
    const character=new URL('../public/characters/'+id+'.json',import.meta.url)
    // Never replace an existing asset, including the built-in recon head.
    await writeFile(model,bytes,{flag:'wx'})
    try {
      await writeFile(character,JSON.stringify(profile,null,2)+'\n',{flag:'wx'})
    } catch(error) {
      await unlink(model)
      throw error
    }
    result.installed=true
    result.preview='http://127.0.0.1:5174/?character='+id
  }
  return result
}

const result=await run().catch(error=>({valid:false,errors:[{field:'import',message:error.message}]}))
console.log(JSON.stringify(result,null,2))
process.exitCode=result.valid?0:1
