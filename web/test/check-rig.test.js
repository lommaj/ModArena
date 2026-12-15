import test from 'node:test'
import assert from 'node:assert/strict'
import { checkRig } from '../tools/rig-diagnostic.js'
import { regions } from '../src/rig-map.js'
import foundry from '../public/mods/foundry.json' with {type:'json'}
import vega from '../public/characters/vega.json' with {type:'json'}
import kestrel from '../public/characters/kestrel.json' with {type:'json'}

function coverage(report) {
  assert.deepEqual(report.errors,[])
  assert.ok(report.valid && report.handoff)
  assert.deepEqual(Object.keys(report.regions),regions)
  assert.equal(report.regions.Pelvis.joint,'root')
  for(const id of regions.slice(1)) {
    const entry=report.regions[id]
    assert.ok(entry.isolated && entry.meshes>0 && report.regions[entry.parent],id)
    assert.ok(['hinge','ball'].includes(entry.joint))
  }
  assert.deepEqual(report.chain,['UpperArm_R','Forearm_R','Hand_R','Thigh_R','Shin_R','Chest','Head'])
  assert.equal(report.resets,15)
}

test('Vega checks both sides of all fourteen shared seams and resets each trial',async()=>{
  const report=await checkRig(vega)
  coverage(report)
  assert.deepEqual(report.warnings,[])
  assert.equal(report.regions.Chest.bone,'Spine02')
  assert.deepEqual(report.seams,{shared:14,fallback:0})
})

test('a procedural mod uses its centre soldier and built-in fallback surfaces',async()=>{
  const report=await checkRig({...foundry,subject:[6,0,-9],damage:{...foundry.damage,breakAfter:6}})
  coverage(report)
  assert.equal(report.name,'Rook')
  assert.deepEqual(report.warnings,[])
  assert.deepEqual(report.seams,{shared:0,fallback:14})
})

test('separate imported pieces warn about fallback patches without failing physics',async()=>{
  const report=await checkRig(kestrel)
  coverage(report)
  assert.ok(report.seams.shared>0 && report.seams.fallback>0)
  assert.equal(report.warnings.length,report.seams.fallback)
  assert.ok(report.warnings.some(w=>w.field==='regions.Head.seam'))
})

test('invalid profiles, missing models and bad bone overrides identify the field',async()=>{
  for(const [patch,field] of [
    [{model:'../vega.glb'},'soldier.model'],
    [{model:'unavailable.glb'},'soldier.model'],
    [{bones:{Head:'UnknownBone'}},'soldier.bones.Head']
  ]) {
    const report=await checkRig({...vega,soldier:{...vega.soldier,...patch}})
    assert.equal(report.valid,false)
    assert.equal(report.errors[0].field,field)
    assert.ok(report.errors[0].message)
  }
  const invalid=await checkRig({...foundry,damage:{...foundry.damage,breakAfter:0}})
  assert.equal(invalid.errors[0].field,'damage.breakAfter')
})
