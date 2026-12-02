import { test } from 'node:test';
import assert from 'node:assert/strict';
import { DatabaseSync } from 'node:sqlite';
import { Registry, validatePresence } from '../src/registry.mjs';

function fixture() {
  const db = new DatabaseSync(':memory:'); let time = 0;
  const sql = { exec(query, ...args) {
    const statement = db.prepare(query);
    if (/^(SELECT|PRAGMA)/i.test(query.trim())) return statement.all(...args);
    statement.run(...args); return [];
  }};
  return { registry: new Registry(sql, () => time), advance: ms => { time += ms; }, close: () => db.close() };
}
const body = (name, server='a'.repeat(64)) => ({ name, server, client: 'Silent', active: false });

test('Cross-client presence supports names without a premium UUID and isolates servers', () => {
  const f=fixture(); const a='1'.repeat(64), b='2'.repeat(64), c='3'.repeat(64);
  assert.equal(f.registry.heartbeat(a,body('Offline_1')).peers.length,0);
  const second=f.registry.heartbeat(b,{...body('Online_2'),client:'CheatBreaker',active:true});
  assert.equal(second.peers[0].name,'Offline_1');
  assert.equal(f.registry.heartbeat(c,body('Other','b'.repeat(64))).peers.length,0);
  f.advance(15000);const first=f.registry.heartbeat(a,body('Offline_1'));
  assert.equal(first.peers[0].active,true);
  assert.deepEqual(Object.keys(first.peers[0]).sort(),['active','client','id','name']);
  f.registry.leave(b);f.advance(15000);
  assert.equal(f.registry.heartbeat(a,body('Offline_1')).peers.length,0);f.close();
});
test('Expiry, throttling and switching servers do not leak stale membership', () => {
  const f=fixture();const a='1'.repeat(64), b='2'.repeat(64);
  f.registry.heartbeat(a,body('One'));assert.equal(f.registry.heartbeat(a,body('One')).status,429);
  f.registry.heartbeat(b,body('Two'));f.advance(45000);
  assert.equal(f.registry.heartbeat(a,body('One')).peers.length,0);
  f.advance(5000);f.registry.heartbeat(b,body('Two'));f.advance(5000);
  assert.equal(f.registry.heartbeat(a,body('One','c'.repeat(64))).peers.length,0);f.close();
});
test('Malformed identifiers, extra credentials and invalid flags are rejected', () => {
  for(const invalid of [null,{}, {...body('Good'),accessToken:'secret'},body('../bad'),{...body('Good'),active:1},{...body('Good'),server:'hostname'}]){
    assert.throws(()=>validatePresence(invalid));
  }
});
