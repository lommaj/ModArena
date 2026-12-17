// Validate local UE match streams against the collector without opening a port.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { basename } from 'node:path';
import { openStore, validate } from './collector.mjs';

const files=process.argv.slice(2);
assert.ok(files.length,'Pass one or more complete match JSONL files');
const db=openStore(':memory:');
let count=0, numbered=0, falls=0;
try {
  for (const file of files) {
    const rows=readFileSync(file,'utf8').trim().split(/\r?\n/).map(line=>validate(JSON.parse(line)));
    assert.equal(rows[0].event,'round.open',file);
    assert.equal(rows.at(-1).event,'round.close',file);
    const lives=new Map(), pending=new Set();
    for(const [index,row] of rows.entries()) {
      assert.equal(row.session,basename(file,'.jsonl').toLowerCase(),file);
      assert.equal(row.seq,index+1,file);
      if(row.event==='participant.spawn' && row.value!==0) {
        assert.equal(row.value,(lives.get(row.actor)??0)+1,'Missing or repeated life in '+file);
        lives.set(row.actor,row.value);
        pending.delete(row.actor);
        numbered++;
      }
      if(row.event==='participant.fall') {
        assert.equal(lives.get(row.actor),row.value,'Wrong life fell in '+file);
        assert.ok(!pending.has(row.actor),'Duplicate fall in '+file);
        pending.add(row.actor);
        falls++;
      }
    }
    assert.equal(pending.size,0,'Missing respawn in '+file);
    assert.equal(db.put(rows).accepted,rows.length,'Conflicting session or event');
    assert.equal(db.put(rows).duplicates,rows.length,'Non-idempotent replay');
    count+=rows.length;
  }
  const totals=db.totals();
  assert.equal(totals.events,count);
  assert.equal(totals.gaps,0);
  assert.equal(totals.sessions,files.length);
  console.log('PASS',{sessions:files.length,events:count,numberedSpawns:numbered,falls});
} finally {
  db.close();
}
