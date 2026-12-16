import test from 'node:test';
import assert from 'node:assert/strict';
import { appendFile, mkdtempDisposable, readFile, writeFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { spawn, spawnSync } from 'node:child_process';
import { once } from 'node:events';
import { setTimeout as sleep } from 'node:timers/promises';
import { fileURLToPath } from 'node:url';
import { collect, HOST, openStore, validate, MAX_BODY, BATCH } from './collector.mjs';
import { createRelay, post, MAX_LINE } from './relay.mjs';

const rows = (await readFile(new URL('fixture.jsonl',import.meta.url),'utf8')).trim().split('\n').map(s => JSON.parse(s));
const lines = list => list.map(row => JSON.stringify(row) + '\n').join('');
const quiet = () => {};

async function setup(t) {
  const temp = await mkdtempDisposable(join(tmpdir(),'ModArena-Stats-'));
  const state = {dir:temp.path,source:join(temp.path,'current.jsonl')};
  state.store = openStore(join(temp.path,'test.sqlite'));
  state.server = await collect(state.store);
  state.port = state.server.port;
  t.after(async () => {
    await state.server?.close();
    state.store.close();
    await temp.remove();
  });
  return state;
}
async function drain(relay) {
  for (let n=0;n<100;n++) if (!await relay.tick()) return;
  assert.fail('relay failed to drain');
}

test('collector outage, exponential retry, bounded queue, recovery and restart',async t => {
  const s = await setup(t);
  await writeFile(s.source,lines(rows.slice(0,8)));
  await s.server.close();
  s.server = null;
  let time = 0;
  const messages = [];
  const relay = createRelay({...s,capacity:3,live:true,now:() => time,warn:text => messages.push(text)});
  await relay.tick();
  assert.equal(relay.report().queued,3);
  assert.equal(relay.report().retries,1);
  await appendFile(s.source,lines(rows.slice(8)));
  time = 249;
  await relay.tick();
  assert.equal(relay.report().retries,1);
  time = 250;
  await relay.tick();
  assert.equal(relay.report().retries,2);
  assert.match(messages[0],/retry in 250 ms/);
  assert.match(messages[1],/retry in 500 ms/);
  s.server = await collect(s.store,s.port);
  time = 749;
  await relay.tick();
  assert.equal(s.store.totals().events,0);
  time = 750;
  await drain(relay);
  assert.equal(relay.report().peak,3);
  assert.equal(relay.report().queued,0);
  assert.equal(relay.report().accepted,rows.length);
  const totals = s.store.totals();
  assert.equal(totals.points,3);
  assert.equal(totals.deaths,2);
  assert.equal(totals.damage,225);
  assert.equal(totals.healing,25);
  assert.equal(totals.gaps,0);
  const retry = createRelay({...s,live:true});
  await drain(retry);
  assert.equal(retry.report().duplicates,rows.length);
  assert.deepEqual(s.store.totals(),totals);
});

test('tail follows split writes and new files, detects gaps and conflicting duplicates',async t => {
  const s = await setup(t);
  const relay = createRelay({source:s.dir,port:s.port,live:true});
  assert.equal(await relay.tick(),false);
  const first = lines([rows[0]]);
  await writeFile(s.source,first.slice(0,80));
  await drain(relay);
  assert.equal(s.store.totals().events,0);
  await appendFile(s.source,first.slice(80) + lines([rows[2]]));
  await drain(relay);
  assert.equal(s.store.totals().gaps,1);
  await appendFile(s.source,lines([rows[1]]));
  await writeFile(join(s.dir,'next.jsonl'),lines([{...rows[0],session:'a'.repeat(32)}]));
  await drain(relay);
  assert.equal(s.store.totals().sessions,2);
  assert.equal(s.store.totals().gaps,0);
  const receipt = await post(s.port,[{...rows[1],value:12},{...rows[0],session:rows[0].session.toLowerCase()}]);
  assert.deepEqual(receipt,{accepted:0,duplicates:1,conflicts:1});
  assert.equal((await post(s.port,[rows[1]])).duplicates,1);
  const response = await fetch('http://' + HOST + ':' + s.port + '/v1/totals',{redirect:'error'});
  assert.deepEqual(await response.json(),s.store.totals());
});

test('reject malformed rows and overlong lines without losing later complete records',async t => {
  const s = await setup(t);
  const relay = createRelay({...s,warn:quiet});
  await writeFile(s.source,'x'.repeat(MAX_LINE * 12) + '\n{}\nnot-json\n');
  await appendFile(s.source,Buffer.from([255,10]));
  await appendFile(s.source,lines([rows[0],{...rows[1],version:2}]) + JSON.stringify(rows[2]));
  await drain(relay);
  relay.finish();
  assert.equal(relay.report().accepted,1);
  assert.equal(relay.report().invalid,6);
  assert.equal(s.store.totals().events,1);
});

test('closed event schema, loopback-only endpoints and hard request limits',async t => {
  const s = await setup(t);
  const endpoint = 'http://' + HOST + ':' + s.port + '/v1/events';
  const send = async (body,extra={}) => (await fetch(endpoint,{
    method:'POST',headers:{'content-type':'application/json',...extra},body,redirect:'error',
  })).status;
  for (const patch of [
    {version:2},{event:'unexpected'},{actor:1},{seq:0},{ms:-1},{ms:1.2},{session:'bad'},
    {profile:'../path'},{map:'not a map'},{value:1},{extra:'unexpected'},
    {event:'impact.damage',value:101},{event:'pickup.health',value:36},
  ]) assert.throws(() => validate({...rows[0],...patch}));
  assert.throws(() => createRelay({...s,capacity:513}));
  assert.throws(() => createRelay({...s,capacity:0}));
  assert.equal(await send('broken'),400);
  assert.equal(await send('[]'),400);
  assert.equal(await send(JSON.stringify([rows[0],{}])),400);
  assert.equal(await send(' '.repeat(MAX_BODY+1)),413);
  assert.equal(await send(JSON.stringify(Array(BATCH+1).fill(rows[0]))),400);
  assert.equal(await send('[]',{'content-type':'text/plain'}),415);
  assert.equal(await send('[]',{origin:'http://example.invalid'}),403);
  assert.equal(s.store.totals().events,0);
});

test('CLI replay persists deduplication across collector processes and flags invalid data',async t => {
  const s = await setup(t);
  await writeFile(s.source,lines(rows));
  const command = fileURLToPath(new URL('stream.mjs',import.meta.url));
  const run = () => spawnSync(process.execPath,[command,'replay','--source',s.source,'--state',s.dir],{encoding:'utf8'});
  const initial = run();
  assert.equal(initial.status,0,initial.stderr);
  assert.equal(JSON.parse(initial.stdout).transfer.accepted,rows.length);
  const second = run();
  assert.equal(second.status,0,second.stderr);
  assert.equal(JSON.parse(second.stdout).transfer.duplicates,rows.length);
  await appendFile(s.source,'{}\n');
  const invalid = run();
  assert.equal(invalid.status,2);
  assert.equal(JSON.parse(invalid.stdout).transfer.invalid,1);
});

test('team scoring and objective events never inflate individual totals',async t => {
  const s = await setup(t);
  const events = [
    ['participant.join',256,-1], ['participant.join',257,1],
    ['objective.take',257,0], ['objective.drop',257,0], ['objective.return',-1,0],
    ['objective.take',257,0], ['objective.capture',257,0], ['score.team',257,1],
    ['score.team',258,2], ['round.win',258,2],
  ].map(([event,actor,value],i) => ({...rows[0],event,actor,value,seq:i+1}));
  assert.equal((await post(s.port,events)).accepted,events.length);
  const totals = s.store.totals();
  assert.equal(totals.points,0);
  assert.equal(totals.teamPoints,2);
  assert.equal(totals.byEvent['objective.capture'],1);
});

test('live CLI starts offline, discovers a new file and streams subsequent appends',async t => {
  const s = await setup(t);
  await s.server.close();
  s.server = null;
  const children = [];
  const command = fileURLToPath(new URL('stream.mjs',import.meta.url));
  function start(...args) {
    const child = spawn(process.execPath,[command,...args,'--port',String(s.port)],{windowsHide:true});
    children.push(child);
    return child;
  }
  async function waitFor(probe) {
    for (let n=0;n<100;n++) {
      if (await probe()) return;
      await sleep(50);
    }
    assert.fail('local relay did not reach expected state');
  }
  try {
    const follow = start('follow','--source',s.dir,'--capacity','3');
    let diagnostics = '';
    follow.stderr.on('data',buf => {diagnostics += buf;});
    await once(follow.stdout,'data',{signal:AbortSignal.timeout(4000)});
    await writeFile(s.source,lines(rows.slice(0,5)));
    await waitFor(() => diagnostics.includes('retry in'));
    const server = start('collect','--state',s.dir);
    await once(server.stdout,'data',{signal:AbortSignal.timeout(4000)});
    const count = async () => {
      const result = await fetch('http://' + HOST + ':' + s.port + '/v1/totals',{redirect:'error'});
      return (await result.json()).events;
    };
    await waitFor(async () => await count() === 5);
    await appendFile(s.source,lines(rows.slice(5)));
    await waitFor(async () => await count() === rows.length);
  } finally {
    for (const child of children) {
      if (child.exitCode !== null || child.signalCode !== null) continue;
      const done = once(child,'exit');
      child.kill();
      await done;
    }
  }
});

test('round switch mask is bounded and session-owned', () => {
  const mask = value => ({ ...rows[0], event:'rules.switches', actor:-1, value });
  for (let n=0;n<=15;n++) assert.equal(validate(mask(n)).value,n);
  for (const n of [-1,16,2.5]) assert.throws(() => validate(mask(n)));
  assert.throws(() => validate({...mask(3), actor:1}));
});

test('relay role, support, counter and barrier events need individual actors and bounded values', () => {
  for (const event of ['relay.role','relay.support','relay.assist','relay.counter','relay.absorb','relay.restore']) {
    const [low,high] = event==='relay.absorb' ? [1,40] : event==='relay.restore' ? [1,35] : [0,5];
    const sample=(value,actor=256)=>({...rows[0], event, actor, value});
    for (const n of [low,high]) assert.equal(validate(sample(n)).value,n);
    for (const n of [low-1,high+1,1.25]) assert.throws(()=>validate(sample(n)));
    assert.throws(()=>validate(sample(low,-1)));
  }
});

test('resumed life refers to the other participant in the same session', () => {
  const sample=(actor,value)=>({...rows[0],event:'participant.resume',actor,value});
  assert.equal(validate(sample(258,256)).value,256);
  for (const pair of [[258,258],[-1,256],[258,-1],[258,2147483648],[258,1.25]])
    assert.throws(()=>validate(sample(...pair)));
});

test('Salt Run buyer, kit, survivor and balance ranges', () => {
  for (const [event,low,high] of [['salt.kit',0,8],['salt.retained',1,8],['salt.drop',1,8],['salt.take',1,8],['salt.credits',0,10],['salt.restore',1,28],['salt.return',1,1],['salt.overtime',4,4],['salt.decider',7,7]]) {
    const row=(value,actor=256)=>({...rows[0],event,actor,value});
    for (const n of [low,high]) assert.equal(validate(row(n)).value,n);
    for (const n of [low-1,high+1,1.25]) assert.throws(()=>validate(row(n)));
    assert.throws(()=>validate(row(low,-1)));
  }
  const sample=(value,actor=256)=>({...rows[0],event:'salt.armor',actor,value});
  assert.equal(validate(sample(25)).value,25);
  for (const n of [0,1,24,26,25.5]) assert.throws(()=>validate(sample(n)));
  assert.throws(()=>validate(sample(25,-1)));
});

test('equipment slot and armor event bounds', () => {
  for (const [event,lo,hi] of [['gear.use',0,8],['pickup.gear',1,8],['pickup.armor',1,25],['impact.armor',1,25]]) {
    const sample=value=>({...rows[0], event, actor:256, value});
    for(const value of [lo,hi]) assert.equal(validate(sample(value)).value,value);
    for(const value of [lo-1,hi+1,1.5]) assert.throws(()=>validate(sample(value)));
  }
});

test('team and life events accept v1 legacy spawns and bounded current identifiers', () => {
  for (const [event,min,max] of [['participant.spawn',0,2147483647],['participant.team',0,1],['participant.fall',1,2147483647]]) {
    const sample = (value,actor=256) => ({...rows[0],event,actor,value});
    for(const value of [min,max]) assert.equal(validate(sample(value)).value,value);
    for(const value of [min-1,max+1,1.5]) assert.throws(()=>validate(sample(value)));
    assert.throws(()=>validate(sample(min,-1)));
  }
});
