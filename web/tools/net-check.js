import { localSocket,movementLab,startServer } from './net.js'
import { HZ,modes } from '../src/config.js'
import { prediction } from '../src/net-movement.js'

const total=HZ,drop=9
function input(tick) {
  return {right:0,forward:1,yaw:0,jump:tick===drop || tick===75,crouch:tick>=58 && tick<67}
}

// Each socket predicts 16 ticks ahead. Withhold a jump deliberately, then
// compare every authoritative snapshot with a separate one-tick reference.
async function client(lab,port,profile) {
  const socket=await localSocket()
  let timeout
  try {
    return await new Promise((resolve,reject)=>{
      const sim=prediction(lab.player(profile)),expected=lab.player(profile)
      let received=0,replayed=0,peak=0,tick=0,late=null,matched=true
      const send=value=>socket.send(JSON.stringify(value),port,'127.0.0.1')
      timeout=setTimeout(()=>reject(Error(profile+' loopback timeout')),5000)
      socket.on('error',reject)
      socket.on('message',(data,from)=>{
        if(from.address!=='127.0.0.1' || from.port!==port)return
        try {
          const packet=JSON.parse(data)
          const result=sim.reconcile(packet)
          if(!result)return
          received++
          replayed+=result.replayed
          peak=Math.max(peak,result.correction)
          while(tick<packet.tick) {
            tick++
            expected.advance(tick===drop?undefined:input(tick))
          }
          const reference=expected.snapshot(tick)
          matched&&=packet.profile===profile && packet.buttons===reference.buttons &&
            packet.state.every((v,i)=>v===reference.state[i])
          if(tick>=total) {
            const {stats}=packet
            const ok=matched && peak>0 && replayed>0 && stats.missing===1 &&
              stats.late===1 && stats.duplicate===1 && !stats.invalid && !stats.future
            resolve({profile,ok,tick,received,replayed,matched,peakCorrection:peak,
              position:packet.state.slice(0,3),stats})
            return
          }
          if(late && tick>drop){send(late);late=null}
          const batch=[]
          while(sim.tick<Math.min(total,tick+16)) {
            const command=sim.predict(input(sim.tick+1))
            if(command.tick===drop)late=command
            else batch.push(command)
          }
          // Even a reversed batch must be consumed in tick order.
          for(const command of batch.reverse()) {
            send(command)
            if(command.tick===8)send(command)
          }
        }catch(error){reject(error)}
      })
      send({join:profile})
    })
  } finally {
    clearTimeout(timeout)
    socket.close()
  }
}

try {
  const lab=movementLab()
  const server=await startServer(lab)
  try {
    const clients=await Promise.all(modes.map(profile=>client(lab,server.port,profile)))
    const ok=clients.every(c=>c.ok)
    console.log(JSON.stringify({ok,transport:'loopback UDP',hz:HZ,snapshotHz:HZ/2,colliders:lab.colliders,clients},null,2))
    if(!ok)process.exitCode=1
  } finally {server.close()}
} catch(error) {
  console.error(JSON.stringify({ok:false,error:error.message}))
  process.exitCode=1
}
