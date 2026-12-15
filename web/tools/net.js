import dgram from 'node:dgram'
import { once } from 'node:events'
import { readFileSync } from 'node:fs'
import * as T from 'three/webgpu'
import cfg from '../public/mods/foundry.json' with {type:'json'}
import { hall } from '../src/hall.js'
import { HZ,modes } from '../src/config.js'
import { authority,netPlayer } from '../src/net-movement.js'
import { withCanvas } from '../test/canvas.js'

const host='127.0.0.1'
const bytes=readFileSync(new URL('../public/move.wasm',import.meta.url))

// Generate the actual hall once, retaining only the movement collider tuples.
export function movementLab() {
  const boxes=[]
  const m=new Proxy({},{get:(o,k)=>o[k]??=new T.MeshStandardMaterial()})
  withCanvas(()=>hall(new T.Scene(),m,cfg,(...box)=>boxes.push(box)))
  return {colliders:boxes.length,player:profile=>netPlayer(bytes,cfg,boxes,profile)}
}

export async function localSocket(port=0) {
  const socket=dgram.createSocket('udp4')
  socket.bind(port,host)
  await once(socket,'listening')
  return socket
}

// Local transport fixture only. Each peer has its own sequence starting with
// tick 1 after joining. The server alone schedules ticks and chooses spawns.
export async function startServer(lab,port=0) {
  const socket=await localSocket(port)
  const peers=new Map()
  const reply=(peer,port)=>{
    const {profile,sim}=peer
    socket.send(JSON.stringify({profile,...sim.snapshot(),stats:sim.stats}),port,host)
  }
  socket.on('message',(data,from)=>{
    if(from.address!==host || data.length>256)return
    let packet
    try {packet=JSON.parse(data)}catch{return}
    let peer=peers.get(from.port)
    if(modes.includes(packet?.join) && Object.keys(packet).length===1) {
      if(!peer && peers.size<8) {
        peer={profile:packet.join,sim:authority(lab.player(packet.join)),last:0}
        peers.set(from.port,peer)
      }
      if(peer)reply(peer,from.port)
    } else if(peer && peer.sim.submit(packet))peer.last=peer.sim.tick
  })
  const ms=1000/HZ
  let previous=performance.now(),debt=0
  const timer=setInterval(()=>{
    const now=performance.now()
    // A suspended process should not wake into an unbounded catch-up storm.
    debt=Math.min(debt+now-previous,ms*8)
    previous=now
    while(debt>=ms) {
      debt-=ms
      for(const [port,peer] of peers) {
        if(peer.sim.tick-peer.last>=3*HZ) {
          peers.delete(port)
          continue
        }
        peer.sim.step()
        if(peer.sim.tick%2===0)reply(peer,port)
      }
    }
  },4)
  function close() {
    clearInterval(timer)
    peers.clear()
    socket.close()
  }
  return {port:socket.address().port,close}
}
