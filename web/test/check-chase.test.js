import test from 'node:test'
import assert from 'node:assert/strict'
import { readFile } from 'node:fs/promises'
import { checkChase } from '../tools/check-chase.js'
import cfg from '../public/mods/foundry.json' with {type:'json'}

const load=async id=>JSON.parse(await readFile(new URL('../public/characters/'+id+'.json',import.meta.url)))

test('the mod check simulates solo and group tags on the actual hall layout',async()=>{
  const errors=[]
  const report=await checkChase(cfg,load,errors)
  assert.deepEqual(errors,[])
  assert.deepEqual(report.warnings,[])
  assert.deepEqual(report.runners.map(r=>r.name),['Vega','Rook','Sentinel'])
  assert.ok(report.runners.every(r=>r.soloTag>r.release))
  assert.equal(report.stationary.tags.length,cfg.chase.tags)
  assert.equal(report.stationary.tags[0].seconds,report.runners[0].soloTag)
  assert.equal(report.stationary.caught,report.stationary.tags.at(-1).seconds)
})

test('a missing course or an obstructed spawn is a field error',async()=>{
  const errors=[]
  await checkChase({...cfg,drill:undefined},load,errors)
  await checkChase({...cfg,spawn:[4.6,0,6.7]},load,errors)
  assert.deepEqual(errors.map(e=>e.field),['drill','spawn'])
})
