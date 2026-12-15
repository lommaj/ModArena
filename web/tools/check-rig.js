import { readFile } from 'node:fs/promises'
import { checkRig } from './rig-diagnostic.js'

const file=process.argv[2]??new URL('../public/characters/vega.json',import.meta.url)
let report
try {
  report=await checkRig(JSON.parse(await readFile(file,'utf8')))
} catch(error) {
  report={valid:false,errors:[{field:'file',message:error.message}],warnings:[]}
}
console.log(JSON.stringify({file,...report},null,2))
process.exitCode=report.valid?0:1
