import { execFile } from 'node:child_process';
import { promisify } from 'node:util';
import { homedir } from 'node:os';
import { join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { readFile, open, opendir, lstat } from 'node:fs/promises';

export const TTL = 8000;
const MAX_ENTRIES = 128;
const MAX_BYTES = 2048;
const schema = JSON.parse(await readFile(new URL('heartbeat.schema.json',import.meta.url),'utf8'));
const fields = schema.properties;
const decoder = new TextDecoder('utf-8',{fatal:true});

export function validate(row,name) {
  if (!row || typeof row !== 'object' || Array.isArray(row)) throw Error('expected a JSON object');
  const required = row.listed ? [...schema.required,...schema.then.required] : schema.required;
  if (Object.keys(row).length !== required.length) throw Error('unexpected fields');
  for (const key of required) {
    const rule = fields[key], value = row[key];
    if (!Object.hasOwn(row,key) || ('const' in rule && value !== rule.const) ||
        (rule.type === 'integer' && (!Number.isInteger(value) || value < rule.minimum || value > rule.maximum)) ||
        (rule.type === 'boolean' && typeof value !== 'boolean') ||
        (rule.pattern && (typeof value !== 'string' || !new RegExp(rule.pattern).test(value))) ||
        (rule.enum && !rule.enum.includes(value))) throw Error('invalid ' + key);
  }
  if (name !== row.port + '.json') throw Error('port must match the filename');
  if (row.listed && row.capacity && row.players > row.capacity) throw Error('players exceeds capacity');
  return row;
}

export async function localIdentity(mods,build) {
  if (build !== undefined && !new RegExp(fields.build.pattern).test(build)) throw Error('invalid --build');
  if (!build) {
    try {
      const engine = join(homedir(),'Epic Games','UE_5.9','Engine','Build','Build.version');
      const meta = JSON.parse(await readFile(engine,'utf8'));
      const components = [meta.MajorVersion,meta.MinorVersion,meta.PatchVersion,meta.Changelist];
      if (components.every(Number.isInteger)) build = components.slice(0,3).join('.') + '-' + components[3];
    } catch { /* A missing local engine leaves build compatibility unknown. */ }
  }
  let hashes = null;
  try {
    const script = fileURLToPath(new URL('profiles.ps1',import.meta.url));
    const {stdout} = await promisify(execFile)('pwsh',['-NoProfile','-NonInteractive','-File',script,'-ModsRoot',resolve(mods)],
      {windowsHide:true,timeout:12000,maxBuffer:32768});
    hashes = JSON.parse(stdout);
  } catch { /* A missing resolver leaves rules compatibility unknown. */ }
  return {build:build ?? null,hashes};
}

export function compatibility(row,local) {
  if (local.build && row.build !== local.build) return 'build';
  const id = row.profile.toUpperCase();
  if (local.hashes && !Object.hasOwn(local.hashes,id)) return 'missing';
  if (local.hashes && local.hashes[id] !== row.rulesHash.toLowerCase()) return 'rules';
  return local.hashes && local.build ? 'match' : 'unknown';
}

async function heartbeat(path,name,now) {
  const file = await open(path,'r');
  try {
    const stat = await file.stat();
    if (!stat.isFile() || stat.size < 1 || stat.size > MAX_BYTES) throw Error('invalid file size');
    const age = now - stat.mtimeMs;
    if (age >= TTL) return 'expired';
    if (age < -1000) throw Error('future file time');
    const data = Buffer.alloc(MAX_BYTES+1);
    const {bytesRead} = await file.read(data,0,data.length,0);
    if (bytesRead !== stat.size) throw Error('partial file');
    const row = validate(JSON.parse(decoder.decode(data.subarray(0,bytesRead))),name);
    if (!row.listed) return 'unlisted';
    return {...row,ageMs:Math.max(0,Math.round(age))};
  } finally {await file.close();}
}

// Files are the sole source of truth. Never extend lifetime by polling the
// directory or by restarting this process.
export async function snapshot(source,local,now = Date.now()) {
  const result = {
    status:'ready',ttlMs:TTL,build:local.build,profilesKnown:local.hashes !== null,
    invalid:0,expired:0,unlisted:0,truncated:false,servers:[],
  };
  let read = 0;
  try {
    if (!(await lstat(source)).isDirectory()) throw Error('expected directory');
    for await (const entry of await opendir(source)) {
      if (!/^[1-9]\d{0,4}\.json$/.test(entry.name)) continue;
      if (++read > MAX_ENTRIES) {result.truncated = true; break;}
      if (!entry.isFile()) {result.invalid++; continue;}
      try {
        const row = await heartbeat(join(source,entry.name),entry.name,now);
        if (typeof row === 'string') {result[row]++; continue;}
        const rulesHash = row.rulesHash.toLowerCase();
        result.servers.push({
          ...row,rulesHash,compatibility:compatibility(row,local),
          full:row.capacity > 0 && row.players >= row.capacity,
          address:'127.0.0.1:' + row.port + '?ArenaRulesHash=' + rulesHash,
        });
      } catch {result.invalid++;}
    }
  } catch (error) {
    result.status = error.code === 'ENOENT' ? 'missing' : 'offline';
    result.servers = [];
  }
  result.servers.sort((a,b) => a.port - b.port);
  return result;
}
