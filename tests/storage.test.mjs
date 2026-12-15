import test from 'node:test';
import assert from 'node:assert/strict';
import {openVault,KEY,LEGACY} from '../src/storage.mjs';
import {world,serialize,tick} from '../src/engine.mjs';
import * as old from './fixtures/genesis.mjs';
function fake(entries={}){
  return {entries,getItem:k=>entries[k]??null,setItem:(k,v)=>{entries[k]=v;}};
}
test('corrupt or inaccessible storage never clobbers a save',()=>{
  for(const raw of ['','{}','null','{']){
    const s=fake({[KEY]:raw}),v=openVault(()=>s);
    assert.ok(v.warning);assert.equal(v.persist(v.initial),false);assert.equal(s.entries[KEY],raw);
  }
  const v=openVault(()=>{throw Error('blocked');});
  assert.ok(v.warning);assert.equal(v.initial.agents.length,12);
});
test('legacy upgrade reads the old key once and preserves it',()=>{
  const raw=old.serialize(old.tick(old.world(73,2)));
  const s=fake({[LEGACY]:raw}),v=openVault(()=>s);
  assert.equal(v.initial.tick,1);assert.ok(v.persist(tick(v.initial)));assert.equal(s.entries[LEGACY],raw);
  assert.equal(openVault(()=>s).initial.tick,2);
});
test('restore only replaces valid worlds and retains a pre-import backup',()=>{
  const s=fake(),v=openVault(()=>s);v.persist(v.initial);
  const raw=s.entries[KEY];assert.throws(()=>v.replace('{}',v.initial));assert.equal(s.entries[KEY],raw);
  const {next,key}=v.replace(serialize(world(73,2)),v.initial);
  assert.equal(s.entries[key],raw);assert.equal(s.entries[KEY],serialize(next));assert.equal(next.agents.length,2);
});
test('quota and stale sequential writes are surfaced',()=>{
  const s=fake(),v=openVault(()=>s),v2=openVault(()=>s);v.persist(v.initial);
  assert.equal(v2.persist(tick(v2.initial)),false);assert.ok(v2.warning);
  s.setItem=()=>{throw Error('quota');};
  assert.equal(v.persist(tick(v.initial)),false);assert.ok(v.warning);
});
