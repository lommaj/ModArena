import { test } from 'node:test'
import assert from 'node:assert/strict'
import * as T from 'three/webgpu'
import { fragments } from '../src/fragments.js'
import { vec } from '../src/mesh.js'
import { STEP,HZ } from '../src/config.js'

function fixture(boxes=[]) {
  const scene=new T.Scene(),marks=[]
  const patches={add({point,box,normal},size,v){
    marks.push({point:point.clone(),box,normal:normal.clone(),size,v:v.clone()})
  }}
  const fx=fragments(scene,{},boxes,patches)
  const batches=scene.children
  const draw=()=>{
    fx.draw()
    return batches.flatMap(b=>Array.from({length:b.count},(_,i)=>{
      const matrix=new T.Matrix4()
      b.getMatrixAt(i,matrix)
      assert.ok(matrix.elements.every(Number.isFinite))
      return matrix
    }))
  }
  function run(ticks=1) {
    for(let i=0;i<ticks;i++)fx.step(STEP)
    return draw().map(matrix=>vec().setFromMatrixPosition(matrix))
  }
  return {fx,marks,batches,draw,run}
}

test('scene-wide pool reuses the same meshes, reseeds, expires and respects pause',()=>{
  const {fx,draw,batches,run}=fixture()
  function burst(){
    for(const surface of ['skin','cloth','vest','plate'])fx.emit(vec(),vec(),vec(0,0,1),surface,12)
  }
  fx.emit(vec(),vec(),vec(),'skin',0)
  assert.equal(fx.count,0)
  burst()
  run(12)
  const initial=draw()
  assert.equal(initial.length,48)
  assert.equal(batches.length,3)
  for(const b of batches){
    assert.ok(b.count>0)
    assert.equal(b.geometry.attributes.position.count,b.geometry.attributes.color.count)
    assert.ok(b.geometry.attributes.normal.array.every(Number.isFinite))
  }
  const resources=batches.map(b=>b.instanceMatrix)
  const versions=resources.map(a=>a.version)
  fx.step(0)
  assert.deepEqual(draw(),initial)
  assert.deepEqual(resources.map(a=>a.version),versions)
  for(let i=0;i<5;i++)burst()
  assert.equal(fx.count,72)
  assert.equal(draw().length,72)
  fx.clear()
  assert.equal(fx.count,0)
  assert.ok(batches.every(b=>b.count===0))
  burst()
  run(12)
  assert.deepEqual(draw(),initial)
  assert.ok(resources.every((a,i)=>a===batches[i].instanceMatrix))
  assert.equal(run(13*HZ).length,0)
  assert.equal(fx.count,0)
})

test('separation inherits the point velocity, with independent local scatter and spin',()=>{
  const a=fixture(),b=fixture()
  const origin=vec(.7,1.1,-.3),offset=vec(-3,.6,1.2),normal=vec(1,0,0)
  a.fx.emit(origin,offset,normal,'skin',7)
  b.fx.emit(origin,vec(),normal,'skin',7)
  const start=a.draw()
  const x=a.run(16),y=b.run(16)
  for(let i=0;i<x.length;i++) {
    assert.ok(x[i].clone().sub(y[i]).distanceTo(offset.clone().multiplyScalar(16*STEP))<1e-6)
    assert.notEqual(start[i].elements[1],a.draw()[i].elements[1])
  }
  assert.ok(x[0].distanceTo(x[1])>.05)
  assert.deepEqual(origin,vec(.7,1.1,-.3))
  assert.deepEqual(offset,vec(-3,.6,1.2))
})

test('sweeps reach the first thin surface, including downward contact with a raised tread',()=>{
  const wall=new T.Box3(vec(.18,-3,-3),vec(.19,3,3))
  const back=new T.Box3(vec(.28,-3,-3),vec(.29,3,3))
  const a=fixture([back,wall])
  a.fx.emit(vec(0,1,0),vec(60,0,0),vec(1,0,0),'skin',12)
  const p=a.run()
  assert.ok(p.every(v=>v.x<.18))
  const after=a.run()
  assert.ok(after.every((v,i)=>v.x<p[i].x))
  assert.equal(a.marks.length,4)
  for(const m of a.marks) {
    assert.equal(m.box,wall)
    assert.equal(m.point.x,.18)
    assert.equal(m.normal.x,-1)
    assert.ok(m.v.x>50)
  }
  const tread=new T.Box3(vec(-3,1,-3),vec(3,1.01,3))
  const b=fixture([tread])
  b.fx.emit(vec(0,1.18,0),vec(0,-60,0),vec(0,-1,0),'plate',8)
  assert.ok(b.run().every(v=>v.y>1.01))
  assert.equal(b.marks.length,0)
})

test('floor rest skips uploads, occluded waves stay quiet and a second wave can lift settled debris',()=>{
  const floor=new T.Box3(vec(-100,-.2,-100),vec(100,0,100))
  const {fx,batches,run,marks}=fixture([floor])
  fx.emit(vec(0,1,0),vec(0,-1,0),vec(0,-1,0),'skin',12)
  fx.emit(vec(0,.001,0),vec(),vec(0,1,0),'plate',12)
  const rest=run(3*HZ)
  assert.equal(rest.length,24)
  assert.ok(rest.every(v=>v.y>0 && v.y<.03))
  assert.equal(marks.length,4)
  const versions=batches.map(b=>b.instanceMatrix.version)
  const centre=vec(0,0,0)
  fx.wave(centre,()=>0)
  assert.deepEqual(run(HZ),rest)
  assert.deepEqual(batches.map(b=>b.instanceMatrix.version),versions)
  fx.wave(centre,p=>p.x>0?1:0)
  const lifted=run(8)
  assert.ok(rest.some(p=>p.x>0) && rest.some(p=>p.x<0))
  for(const [i,p] of rest.entries()) {
    if(p.x>0)assert.ok(lifted[i].y>p.y+.12)
    else assert.deepEqual(lifted[i],p)
  }
  run(2*HZ)
  assert.equal(marks.length,4)
})
