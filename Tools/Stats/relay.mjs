import { request } from 'node:http';
import { lstat, open, opendir } from 'node:fs/promises';
import { join } from 'node:path';
import { HOST, BATCH, validate } from './collector.mjs';

export const MAX_LINE = 2048;
export const MAX_FILES = 2048;
const decoder = new TextDecoder('utf-8',{fatal:true});

// Deliberately use a numeric loopback address and no redirects or proxy agent.
export function post(port,rows) {
  const payload = JSON.stringify(rows);
  return new Promise((resolve,reject) => {
    const req = request({
      hostname:HOST, port, agent:false, path:'/v1/events', method:'POST',
      headers:{'content-type':'application/json','content-length':Buffer.byteLength(payload)},
      signal:AbortSignal.timeout(3000),
    }, res => {
      let body = '';
      res.setEncoding('utf8');
      res.on('error',reject);
      res.on('data',chunk => {
        body += chunk;
        if (body.length > 4096) req.destroy(Error('oversized collector response'));
      });
      res.on('end',() => {
        if (res.statusCode !== 200) return reject(Error('collector status ' + res.statusCode));
        try {
          const receipt = JSON.parse(body);
          const counts = [receipt.accepted,receipt.duplicates,receipt.conflicts];
          if (!counts.every(n => Number.isInteger(n) && n >= 0) || counts.reduce((a,b) => a+b,0) !== rows.length)
            throw Error('incomplete collector receipt');
          resolve(receipt);
        } catch (error) {reject(error);}
      });
    });
    req.on('error',reject);
    req.end(payload);
  });
}

async function inputs(source,live) {
  let stat;
  try {stat = await lstat(source);}
  catch (error) {if (live && error.code === 'ENOENT') return []; throw error;}
  if (stat.isFile() && source.toLowerCase().endsWith('.jsonl')) return [source];
  if (!stat.isDirectory()) throw Error('source must be a local directory or .jsonl file');
  const paths = [];
  for await (const entry of await opendir(source)) {
    if (!entry.isFile() || !entry.name.toLowerCase().endsWith('.jsonl')) continue;
    paths.push(join(source,entry.name));
    if (paths.length > MAX_FILES) throw Error('source exceeds 2048 JSONL files, replay smaller folders');
  }
  return paths.sort();
}

// JSONL files remain the durable backlog. A full FIFO pauses reads and every
// process restart replays from byte zero against the persistent dedupe key.
export function createRelay({source,port,capacity=128,live=false,now=Date.now,warn=console.error}) {
  if (!Number.isInteger(capacity) || capacity < 1 || capacity > 512) throw Error('capacity must be 1 to 512');
  const queue = [];
  const files = new Map();
  const buffer = Buffer.alloc(16384);
  const stats = {accepted:0,duplicates:0,conflicts:0,invalid:0,retries:0,peak:0};
  let retryAt = 0, delay = 250;
  function bad(path,state,reason) {
    stats.invalid++;
    if (stats.invalid <= 5) warn(path + ':' + state.line + ' ' + reason);
  }

  async function readChunk(path) {
    const handle = await open(path,'r');
    try {
      const info = await handle.stat();
      if (!info.isFile()) throw Error('expected regular file ' + path);
      let state = files.get(path);
      if (!state || state.inode !== info.ino || info.size < state.offset) {
        state = {inode:info.ino,offset:0,line:1,tail:Buffer.alloc(0),over:false};
        files.set(path,state);
      }
      if (info.size === state.offset) return false;
      const {bytesRead} = await handle.read(buffer,0,buffer.length,state.offset);
      let start = 0;
      while (start < bytesRead && queue.length < capacity) {
        const end = buffer.subarray(0,bytesRead).indexOf(10,start);
        const part = buffer.subarray(start,end < 0 ? bytesRead : end);
        state.over ||= state.tail.length + part.length > MAX_LINE;
        if (!state.over) state.tail = Buffer.concat([state.tail,part]);
        start = end < 0 ? bytesRead : end + 1;
        if (end < 0) break;
        if (state.over) bad(path,state,'line exceeds 2048 bytes');
        else {
          try {queue.push(validate(JSON.parse(decoder.decode(state.tail))));}
          catch (error) {bad(path,state,error instanceof SyntaxError ? 'invalid JSON' : error.message);}
        }
        state.line++;
        state.over = false;
        state.tail = Buffer.alloc(0);
      }
      state.offset += start;
      return start > 0;
    } finally {await handle.close();}
  }

  return {
    report:() => ({...stats,files:files.size,queued:queue.length}),
    async tick() {
      let read = false;
      if (queue.length < capacity) {
        const paths = await inputs(source,live);
        const present = new Set(paths);
        for (const path of files.keys()) if (!present.has(path)) files.delete(path);
        for (const path of paths) {
          if (queue.length >= capacity) break;
          if (await readChunk(path)) read = true;
        }
        stats.peak = Math.max(stats.peak,queue.length);
      }
      if (queue.length && now() >= retryAt) {
        const batch = queue.slice(0,BATCH);
        try {
          const receipt = await post(port,batch);
          for (const key of ['accepted','duplicates','conflicts']) stats[key] += receipt[key];
          if (receipt.conflicts) warn('conflicting session + seq rows kept their first value: ' + receipt.conflicts);
          queue.splice(0,batch.length);
          read = true; // The previous read may have stopped at queue capacity.
          retryAt = 0;
          delay = 250;
        } catch (error) {
          stats.retries++;
          retryAt = now() + delay;
          warn('collector unavailable (' + error.message + '), retry in ' + delay + ' ms, queued ' + queue.length);
          delay = Math.min(delay * 2,8000);
        }
      }
      return read || queue.length > 0;
    },
    finish() {
      for (const [path,state] of files) {
        if (state.tail.length || state.over) bad(path,state,'unterminated line, use follow for a live file');
      }
    },
  };
}
