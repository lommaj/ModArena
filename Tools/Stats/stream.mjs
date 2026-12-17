import { parseArgs } from 'node:util';
import { mkdir } from 'node:fs/promises';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { collect, HOST, openStore } from './collector.mjs';
import { createRelay } from './relay.mjs';

const output = obj => console.log(JSON.stringify(obj));
const usage = 'node Tools/Stats/stream.mjs replay|collect|follow|totals [--source Saved/Stats] [--state Saved/StatsStream] [--port 17973] [--capacity 128]';

async function main() {
  const {positionals,values} = parseArgs({allowPositionals:true, options:{
    source:{type:'string'}, state:{type:'string'}, port:{type:'string'}, capacity:{type:'string'},
  }});
  const [mode] = positionals;
  const allowed = {collect:['state','port'],follow:['source','port','capacity'],replay:['source','state','capacity'],totals:['state']};
  if (positionals.length !== 1 || !Object.hasOwn(allowed,mode) || Object.keys(values).some(k => !allowed[mode].includes(k)))
    throw Error(usage);
  const {source='Saved/Stats',state='Saved/StatsStream'} = values;
  const port = Number(values.port ?? 17973);
  const capacity = Number(values.capacity ?? 128);
  if (!Number.isInteger(port) || port < 1024 || port > 65535) throw Error('port must be 1024 to 65535');
  let store, server, relay;
  let stop = false;
  process.once('SIGINT',() => {stop = true;});
  process.once('SIGTERM',() => {stop = true;});
  try {
    if (mode !== 'follow') {
      await mkdir(state,{recursive:true});
      store = openStore(join(state,'arena.sqlite'));
    }
    if (mode === 'totals') return output(store.totals());
    if (mode === 'collect' || mode === 'replay') server = await collect(store,mode === 'collect' ? port : 0);
    if (mode === 'collect') {
      output({listening:HOST + ':' + port, state});
      while (!stop) await sleep(250);
      return;
    }
    relay = createRelay({source,port:server?.port ?? port,capacity,live:mode === 'follow'});
    if (mode === 'follow') {
      output({following:source,collector:HOST + ':' + port,capacity});
      while (!stop) {
        const busy = await relay.tick();
        await sleep(busy ? 50 : 500);
      }
      return;
    }
    while (!stop && await relay.tick()) {
      if (relay.report().retries > 3) throw Error('replay stopped after four failed deliveries');
      if (relay.report().retries) await sleep(100);
    }
    if (!stop) relay.finish();
    if (!relay.report().files) throw Error('no .jsonl files in ' + source);
  } finally {
    if (relay) {
      const transfer = relay.report();
      output({transfer,totals:store?.totals()});
      if (transfer.invalid || transfer.conflicts || transfer.queued || (stop && mode === 'replay')) process.exitCode = 2;
    }
    await server?.close();
    store?.close();
  }
}
main().catch(error => {console.error(error.message); process.exitCode = 1;});
