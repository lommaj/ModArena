import { createServer } from 'node:http';
import { DatabaseSync } from 'node:sqlite';

export const HOST = '127.0.0.1';
export const BATCH = 32;
export const MAX_BODY = 32768;
const columns = ['version','session','seq','ms','event','actor','value','map','profile'];
const MAX_INT = 2147483647;
const types = new Map([
  ['round.open', [0,0]], ['round.close', [0,0]], ['round.overtime',[0,0]], ['mod.active', [1,99]], ['rules.switches', [0,15]],
  ['participant.join', [-1,1]], ['participant.leave', [0,0]], ['participant.spawn', [0,MAX_INT]],
  ['participant.resume',[0,MAX_INT]], ['participant.team', [0,1]], ['participant.fall', [1,MAX_INT]],
  ['objective.return', [0,1]], ['objective.drop', [0,1]], ['objective.take', [0,1]],
  ['objective.freeze', [0,1]], ['objective.thaw', [0,1]],
  ['objective.capture', [0,1]], ['score.team', [1,MAX_INT]],
  ['gear.use', [0,8]], ['pickup.gear', [1,8]], ['pickup.armor', [1,25]], ['impact.armor', [1,25]],
  ['salt.armor',[25,25]], ['salt.credits',[0,10]], ['salt.kit',[0,8]], ['salt.retained',[1,8]], ['salt.drop',[1,8]], ['salt.take',[1,8]], ['salt.restore',[1,28]], ['salt.return',[1,1]], ['salt.overtime',[4,4]], ['salt.decider',[7,7]],
  ['relay.role',[0,5]], ['relay.support',[0,5]], ['relay.assist',[0,5]], ['relay.counter',[0,5]], ['relay.absorb',[1,40]], ['relay.restore',[1,35]],
  ['movement.pad', [0,0]], ['pickup.health', [1,35]], ['impact.damage', [1,100]],
  ['score.frags', [1,MAX_INT]], ['score.deaths', [1,MAX_INT]], ['round.win', [1,MAX_INT]],
]);

// Validate against AArenaMode::Record. Discard any fields outside this contract.
export function validate(row) {
  if (!row || typeof row !== 'object' || Array.isArray(row) ||
      Object.keys(row).length !== columns.length || !columns.every(k => Object.hasOwn(row,k)))
    throw Error('expected exactly ' + columns.join(', '));
  if (row.version !== 1) throw Error('unsupported version, expected 1');
  if (typeof row.session !== 'string' || !/^[0-9a-f]{32}$/i.test(row.session)) throw Error('session requires 32 hex digits');
  for (const k of ['map','profile']) {
    if (typeof row[k] !== 'string' || !/^[a-zA-Z0-9_-]{1,40}$/.test(row[k])) throw Error('invalid ' + k);
  }
  if (row.event==='participant.resume' && row.actor===row.value) throw Error('resume requires distinct player IDs');
  if (['participant.resume','participant.team','participant.fall','participant.spawn','salt.armor','salt.credits','salt.kit','salt.retained','salt.drop','salt.take','salt.restore','salt.return','salt.overtime','salt.decider','relay.role','relay.support','relay.assist','relay.counter','relay.absorb','relay.restore'].includes(row.event) && row.actor < 0)
    throw Error('player event requires an actor');
  const range = types.get(row.event);
  if (!range) throw Error('unknown event');
  for (const [key,min,max] of [['seq',1,MAX_INT],['actor',-1,MAX_INT],['ms',0,MAX_INT],['value',...range]]) {
    if (!Number.isInteger(row[key]) || row[key] < min || row[key] > max)
      throw Error(key + ' must be an integer from ' + min + ' to ' + max);
  }
  if (['round.open','round.close','mod.active','rules.switches'].includes(row.event) && row.actor !== -1)
    throw Error('session events require actor -1');
  return { ...row, session: row.session.toLowerCase() };
}

export function openStore(path) {
  const db = new DatabaseSync(path);
  db.exec(`
    PRAGMA busy_timeout=2000;
    PRAGMA journal_mode=WAL;
    CREATE TABLE IF NOT EXISTS events(
      version INTEGER, session TEXT, seq INTEGER, ms INTEGER, event TEXT,
      actor INTEGER, value INTEGER, map TEXT, profile TEXT,
      PRIMARY KEY(session,seq)
    ) STRICT, WITHOUT ROWID;
  `);
  const add = db.prepare('INSERT INTO events VALUES(?,?,?,?,?,?,?,?,?) ON CONFLICT(session,seq) DO NOTHING');
  const lookup = db.prepare('SELECT * FROM events WHERE session=? AND seq=?');
  const summary = db.prepare(`
    WITH sessions AS (
      SELECT session, MAX(seq) - COUNT(*) AS missing FROM events GROUP BY session
    ), players AS (
      SELECT session, actor,
        MAX(CASE WHEN event='score.frags' THEN value ELSE 0 END) AS points,
        MAX(CASE WHEN event='score.deaths' THEN value ELSE 0 END) AS deaths
      FROM events GROUP BY session, actor
    )
    SELECT COUNT(*) AS events,
      (SELECT COUNT(*) FROM sessions) AS sessions,
      (SELECT COALESCE(SUM(missing),0) FROM sessions) AS gaps,
      (SELECT COALESCE(SUM(points),0) FROM players) AS points,
      (SELECT COALESCE(SUM(deaths),0) FROM players) AS deaths,
      COUNT(CASE WHEN event='score.team' THEN 1 END) AS teamPoints,
      COALESCE(SUM(CASE WHEN event='impact.damage' THEN value END),0) AS damage,
      COALESCE(SUM(CASE WHEN event='pickup.health' THEN value END),0) AS healing
    FROM events
  `);
  const counts = db.prepare('SELECT event, COUNT(*) AS n FROM events GROUP BY event ORDER BY event');
  return {
    close: () => db.close(),
    totals: () => ({...summary.get(), byEvent:Object.fromEntries(counts.all().map(r => [r.event,r.n]))}),
    put(rows) {
      const receipt = {accepted:0, duplicates:0, conflicts:0};
      db.exec('BEGIN IMMEDIATE');
      try {
        for (const row of rows) {
          if (add.run(...columns.map(k => row[k])).changes) {
            receipt.accepted++;
          } else {
            const prior = lookup.get(row.session,row.seq);
            if (columns.every(k => prior[k] === row[k])) receipt.duplicates++;
            else receipt.conflicts++;
          }
        }
        db.exec('COMMIT');
        return receipt;
      } catch (error) {
        db.exec('ROLLBACK');
        throw error;
      }
    },
  };
}

export async function collect(store, port = 0) {
  const server = createServer({headersTimeout:3000,requestTimeout:5000,keepAliveTimeout:1000}, async (req,res) => {
    const send = (status,body) => {
      res.writeHead(status, {'content-type':'application/json','cache-control':'no-store','connection':'close'});
      res.end(JSON.stringify(body));
    };
    try {
      if (req.headers.origin || req.headers.host !== HOST + ':' + server.address().port)
        return send(403,{error:'use the local Node client'});
      if (req.method === 'GET' && req.url === '/v1/totals') return send(200,store.totals());
      if (req.method !== 'POST' || req.url !== '/v1/events') return send(404,{error:'unknown route'});
      if (req.headers['content-type'] !== 'application/json') return send(415,{error:'expected application/json'});
      if (Number(req.headers['content-length']) > MAX_BODY) return send(413,{error:'body exceeds 32 KiB'});
      let bytes = 0;
      const chunks = [];
      for await (const chunk of req) {
        bytes += chunk.length;
        if (bytes > MAX_BODY) return send(413,{error:'body exceeds 32 KiB'});
        chunks.push(chunk);
      }
      let rows;
      try {
        const input = JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(Buffer.concat(chunks)));
        if (!Array.isArray(input) || !input.length || input.length > BATCH) throw Error('expected 1 to 32 events');
        rows = input.map(validate);
      } catch (error) {
        return send(400,{error:error.message});
      }
      send(200,store.put(rows));
    } catch {
      if (!res.headersSent) send(503,{error:'local storage unavailable'});
    }
  });
  server.maxConnections = 8;
  await new Promise((resolve,reject) => {
    server.once('error',reject);
    server.listen(port,HOST,resolve);
  });
  return {
    port:server.address().port,
    close:() => new Promise(resolve => {server.close(resolve);server.closeAllConnections();}),
  };
}
