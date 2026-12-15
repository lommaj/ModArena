import { test } from 'node:test'
import assert from 'node:assert/strict'
import { HZ,modes } from '../src/config.js'
import { prediction,authority,leadLimit } from '../src/net-movement.js'
import { movementLab } from '../tools/net.js'

const lab=movementLab()
const walk={forward:1,right:0,yaw:0,jump:false,crouch:false}

test('server accepts only bounded, sequenced input intentions',()=>{
  const server=authority(lab.player('arena'))
  const packet={...walk,tick:1}
  for(const bad of [null,{},[],{...packet,state:[1,2,3]},{...packet,forward:1.1},
    {...packet,jump:'true'},{...packet,yaw:NaN},{...packet,tick:1.2},{...packet,tick:0}])
    assert.equal(server.submit(bad),false)
  assert.equal(server.submit({...packet,tick:leadLimit+1}),false)
  assert.equal(server.submit({...packet,tick:3}),true)
  assert.equal(server.submit(packet),true)
  assert.equal(server.submit({...packet,forward:-1}),false)
  assert.equal(server.tick,0)
  server.step()
  assert.equal(server.submit(packet),false)
  server.step()
  server.step()
  assert.deepEqual(server.stats,{invalid:9,duplicate:1,future:1,late:1,missing:1})
  const reference=lab.player('arena')
  reference.advance(walk)
  reference.advance()
  reference.advance(walk)
  assert.deepEqual(server.snapshot(),reference.snapshot(3))
})

test('bounded prediction can resume after a stalled client falls behind the server',()=>{
  const sim=prediction(lab.player('arena'))
  for(let i=0;i<leadLimit;i++)sim.predict(walk)
  assert.throws(()=>sim.predict(walk),/Waiting/)
  const server=authority(lab.player('arena'))
  for(let i=0;i<leadLimit+4;i++)server.step()
  const packet=server.snapshot()
  assert.equal(sim.reconcile({...packet,buttons:130}),false)
  assert.equal(sim.reconcile({...packet,state:[1]}),false)
  assert.equal(sim.reconcile(packet).replayed,0)
  assert.deepEqual(sim.snapshot(),packet)
  assert.equal(sim.predict(walk).tick,packet.tick+1)
})

for(const mode of modes) {
  test(mode+' restores a buffered jump before replaying held input',()=>{
    const sim=prediction(lab.player(mode)),actual=lab.player(mode)
    const jump={...walk,jump:true}
    // Spawn starts airborne at floor height. The press must survive the
    // landing tick, and holding it means different things in each profile.
    actual.advance(jump)
    const first=actual.snapshot(1)
    assert.ok(first.buttons>1)
    const snapshots=[]
    for(let tick=1;tick<=HZ;tick++) {
      sim.predict(tick===1?walk:jump)
      if(tick>1)actual.advance(jump)
      snapshots.push(actual.snapshot(tick))
      if(tick===6 || tick%16===0) {
        sim.reconcile(snapshots[tick===6?0:tick-7])
        assert.deepEqual(sim.snapshot(),snapshots.at(-1))
      }
    }
    assert.equal(actual.state[6],Number(mode==='tactical'))
  })

  test(mode+' replays only unacknowledged inputs after a late jump and ignores stale snapshots',()=>{
    const server=authority(lab.player(mode)),sim=prediction(lab.player(mode))
    const reference=lab.player(mode)
    let late
    for(let i=1;i<=24;i++) {
      const input={...walk,jump:i===3,right:i>16?1:0}
      const packet=sim.predict(input)
      if(i===3)late=packet
      else assert.ok(server.submit(packet))
      reference.advance(i===3?undefined:input)
    }
    for(let i=0;i<6;i++)server.step()
    const old=server.snapshot()
    assert.equal(server.submit(late),false)
    for(let i=6;i<12;i++)server.step()
    const correction=sim.reconcile(server.snapshot())
    assert.equal(correction.replayed,12)
    assert.ok(correction.correction>.1)
    assert.equal(sim.reconcile(old),false)
    assert.equal(sim.reconcile(server.snapshot()),false)
    assert.deepEqual(sim.snapshot(),reference.snapshot(24))
    for(let i=12;i<24;i++)server.step()
    assert.deepEqual(sim.snapshot(),server.snapshot())
  })

  test(mode+' applies the real hall wall to the authoritative player',()=>{
    const server=authority(lab.player(mode))
    for(let tick=1;tick<=6*HZ;tick++) {
      server.submit({...walk,tick})
      server.step()
    }
    const {state}=server.snapshot()
    assert.ok(Math.abs(state[2]+13.67)<.001)
    assert.equal(state[5],0)
    assert.equal(state[6],1)
  })
}
