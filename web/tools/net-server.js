import { movementLab,startServer } from './net.js'
import { HZ } from '../src/config.js'

try {
  const port=Number(process.argv[2]??7798)
  if(!Number.isInteger(port) || port<0 || port>65535)throw Error('Expected port 0–65535')
  const lab=movementLab()
  const server=await startServer(lab,port)
  console.log(JSON.stringify({host:'127.0.0.1',port:server.port,transport:'udp',hz:HZ,
    snapshotHz:HZ/2,colliders:lab.colliders}))
  process.once('SIGINT',server.close)
  process.once('SIGTERM',server.close)
} catch(error) {
  console.error(JSON.stringify({error:error.message}))
  process.exitCode=1
}
