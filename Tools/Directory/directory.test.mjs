import test from 'node:test';
import assert from 'node:assert/strict';
import { join } from 'node:path';
import { tmpdir } from 'node:os';
import { mkdtempDisposable, writeFile, utimes, unlink } from 'node:fs/promises';
import { setTimeout as sleep } from 'node:timers/promises';
import { validate, compatibility, snapshot, TTL, localIdentity } from './registry.mjs';
import { serve } from './serve.mjs';
import { filterServers, modifiers } from './browser.mjs';

const host = {
  version:1,listed:true,port:17870,map:'PumpHouse',profile:'FOUNDRY',playlist:'DM',
  players:2,capacity:8,scoreA:4,scoreB:1,goal:12,switches:3,
  build:'5.9.0-61469031',rulesHash:'0b22a52e7ee18fac08cc8bfdb4ec4bbe',
};
const local = {build:host.build,hashes:{FOUNDRY:host.rulesHash}};
const unlist = {version:1,listed:false,port:host.port};
async function fixture(t) {
  const dir = await mkdtempDisposable(join(tmpdir(),'ModArena-Directory-'));
  const source = dir.path;
  const path = join(source,'17870.json');
  const s = {source,path,write:row => writeFile(path,JSON.stringify(row))};
  t.after(async () => {await s.server?.close();await dir.remove();});
  return s;
}
const get = async server => {
  const result = await fetch(server.url + 'v1/servers',{redirect:'error'});
  assert.equal(result.status,200);
  return result.json();
};

test('v1 exact fields, bounds and matching file name',() => {
  assert.equal(validate(host,'17870.json'),host);
  assert.equal(validate(unlist,'17870.json'),unlist);
  for (const patch of [
    {version:2},{listed:false},{port:17871},{port:0},{map:'../map'},{profile:'invalid profile'},
    {playlist:'other'},{capacity:1},{players:-1},{scoreA:0.1},{scoreB:-1},{switches:16},
    {goal:0},{build:'bad/path'},{rulesHash:'X'.repeat(32)},{address:'invalid'},{script:'ignored'},
  ]) assert.throws(() => validate({...host,...patch},'17870.json'));
  assert.throws(() => validate({listed:false,port:17870},'17870.json'));
});

test('missing or invalid source goes offline, invalid rows never become join addresses',async t => {
  const s = await fixture(t);
  assert.equal((await snapshot(join(s.source,'no-directory'),local)).status,'missing');
  await s.write(host);
  assert.equal((await snapshot(s.path,local)).status,'offline');
  for (const junk of ['{', 'a'.repeat(2049), '{"version":1}', '{"address":"external"}']){
    await writeFile(s.path,junk);
    const state = await snapshot(s.source,local);
    assert.equal(state.invalid,1);
    assert.equal(state.servers.length,0);
  }
  await s.write(host);
  const future = new Date(Date.now()+60000);
  await utimes(s.path,future,future);
  assert.equal((await snapshot(s.source,local)).invalid,1);
});

test('registry follows live updates, explicit unlisting and deletion across a restart',async t => {
  const s = await fixture(t);
  await s.write(host);
  s.server = await serve({source:s.source,local});
  let row = (await get(s.server)).servers[0];
  assert.equal(row.address,'127.0.0.1:17870?ArenaRulesHash=' + host.rulesHash);
  assert.equal(row.compatibility,'match');
  assert.equal(row.full,false);
  await s.write({...host,playlist:'TDM',scoreA:6,scoreB:2,players:8,switches:15});
  row = (await get(s.server)).servers[0];
  assert.equal(row.scoreA,6);
  assert.equal(row.scoreB,2);
  assert.equal(row.full,true);
  assert.equal(row.switches,15);
  await s.server.close();
  s.server = await serve({source:s.source,local});
  assert.equal((await get(s.server)).servers.length,1);
  await s.write(unlist);
  const state = await get(s.server);
  assert.equal(state.unlisted,1);
  assert.equal(state.servers.length,0);
  await s.write({...host,capacity:0,players:30});
  assert.equal((await get(s.server)).servers[0].full,false);
  await unlink(s.path);
  assert.equal((await get(s.server)).servers.length,0);
});

test('live HTTP listing expires without another write, then a fresh beacon restores it',async t => {
  const s = await fixture(t);
  await s.write(host);
  s.server = await serve({source:s.source,local});
  const prior = new Date(Date.now() - TTL + 1500);
  await utimes(s.path,prior,prior);
  assert.equal((await get(s.server)).servers.length,1);
  await sleep(1650);
  const stale = await get(s.server);
  assert.equal(stale.expired,1);
  assert.equal(stale.servers.length,0);
  await s.server.close();
  s.server = await serve({source:s.source,local});
  assert.equal((await get(s.server)).servers.length,0);
  await s.write({...host,map:'Spillway'});
  assert.equal((await get(s.server)).servers[0].map,'Spillway');
});

test('loopback page is read-only and serves only its own assets',async t => {
  const s = await fixture(t);
  s.server = await serve({source:s.source,local});
  const url = s.server.url;
  assert.match(url,/^http:\/\/127\.0\.0\.1:17974\/$/);
  const page = await fetch(url);
  assert.match(page.headers.get('content-security-policy'),/connect-src 'self'/);
  assert.match(await page.text(),/Server browser/);
  for (const path of ['style.css','browser.mjs']) assert.equal((await fetch(url+path)).status,200);
  assert.equal((await fetch(url+'registry.mjs')).status,404);
  assert.equal((await fetch(url+'v1/servers',{method:'POST'})).status,405);
  assert.equal((await fetch(url+'v1/servers',{headers:{origin:'http://example.invalid'}})).status,403);
});

test('compatible, incompatible, full and unknown cases are filterable',() => {
  assert.equal(compatibility(host,local),'match');
  assert.equal(compatibility({...host,build:'other'},local),'build');
  assert.equal(compatibility({...host,rulesHash:'f'.repeat(32)},local),'rules');
  assert.equal(compatibility({...host,profile:'OTHER'},local),'missing');
  assert.equal(compatibility(host,{hashes:null,build:null}),'unknown');
  const rows = [
    {...host,compatibility:'match',full:false},
    {...host,port:17871,map:'Spillway',profile:'Orbit',playlist:'CTF',compatibility:'rules',full:true},
  ];
  for (const query of ['pump house','PumpHouse','17870','foundry']){
    assert.deepEqual(filterServers(rows,{query}),[rows[0]]);
  }
  assert.deepEqual(filterServers(rows,{mode:'CTF'}),[rows[1]]);
  assert.deepEqual(filterServers(rows,{open:true}),[rows[0]]);
  assert.deepEqual(filterServers(rows,{match:true}),[rows[0]]);
  assert.equal(filterServers(rows,{mode:'CTF',match:true}).length,0);
  assert.equal(modifiers(15),'Low gravity  /  Double jump  /  Rocket jump  /  Fictional penetration');
  assert.equal(modifiers(0),'');
});

test('installed Foundry resolves through the same local profile preflight',async () => {
  const identity = await localIdentity('Mods',host.build);
  assert.equal(identity.hashes?.FOUNDRY,host.rulesHash);
  assert.equal(compatibility(host,identity),'match');
});
