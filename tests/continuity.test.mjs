import test from 'node:test';
import assert from 'node:assert/strict';
import * as old from './fixtures/genesis.mjs';
import {world,tick,restore,serialize,touch,isNight} from '../src/engine.mjs';
test('real v1 history migrates without reseeding or discarding experiences',()=>{
  const w=old.world(42,12);
  for(let i=0;i<500;i++){old.tick(w);if(i%14===0)old.touch(w,'life-1');}
  const raw=old.serialize(w),v=restore(raw);
  const {rhythm,agents,...base}=v;
  assert.equal(rhythm,1);
  assert.deepEqual({...base,agents:agents.map(({heading,remaining,trust,...a})=>a)},w);
  assert.equal(serialize(restore(serialize(v))),serialize(v));
  assert.equal(old.serialize(w),raw);
});
test('absence fades a bond without rewriting history',()=>{
  const w=world(97,2);
  for(const a of w.agents){a.x=.5;a.y=.5;a.personality.sociability=1;}
  tick(w);
  const [a,b]=w.agents,start=structuredClone(a.relationships[b.id]);
  for(let i=0;i<200;i++){a.x=.1;b.x=.9;tick(w);}
  const bond=a.relationships[b.id];
  assert.ok(bond.affinity>0&&bond.affinity<start.affinity);
  assert.equal(bond.encounters,start.encounters);
  assert.equal(bond.lastTick,start.lastTick);
  assert.deepEqual(bond,b.relationships[a.id]);
});
test('only changing prior affinity can change approach versus retreat',()=>{
  const w=world(42,2); w.tick=116;
  for(const [i,a] of w.agents.entries()){
    a.x=.5+i*.12;a.y=.5;a.energy=.9;
    a.personality={curiosity:.2,sociability:.42,sensitivity:.35};
    a.relationships[w.agents[1-i].id]={affinity:.8,encounters:10,lastTick:109};
  }
  const cold=restore(serialize(w));
  for(const a of cold.agents)Object.values(a.relationships)[0].affinity=0;
  tick(cold);tick(w);
  assert.equal(w.agents[0].action,'socialize');
  assert.equal(cold.agents[0].action,'retreat');
});
test('touch trust outlives episodes and stays local',()=>{
  const w=world(14,2),[a,b]=w.agents;
  for(let i=0;i<150;i++){touch(w,a.id);tick(w);tick(w);}
  assert.equal(a.memory.length,64);assert.ok(a.memory[0].tick>0);
  assert.ok(restore(serialize(w)).agents[0].trust>.99);
  assert.equal(b.trust,.5);assert.ok(!b.memory.some(m=>m.type==='touch'));
  const before=a.trust; touch(w,a.id,'poke');assert.ok(a.trust<before);
});
test('bad extensions, asymmetric bonds, stale and oversized snapshots are rejected',()=>{
  const input=world(42,2);
  for(const edit of [w=>w.rhythm=2,w=>w.agents[0].heading=-1,w=>w.agents[0].trust=1.1,
    w=>w.agents[0].remaining=9,w=>w.agents[0].memory.push({tick:1,type:'touch',kind:'poke'}),
    w=>w.agents[0].relationships['life-2']={affinity:.5,lastTick:0,encounters:1},
    w=>w.agents.push(w.agents[0]),w=>w.extra=true]){
    const w=structuredClone(input);edit(w);assert.throws(()=>restore(serialize(w)));
  }
  assert.throws(()=>restore(' '.repeat(1_000_001)));
  assert.throws(()=>world(42,65));
});
test('phase boundaries and replay of touch inputs across a save',()=>{
  assert.deepEqual([119,120,239,240].map(isNight),[false,true,true,false]);
  const a=world(97,12);
  for(let i=0;i<119;i++)tick(a);
  const b=restore(serialize(a));
  for(let i=0;i<350;i++) for(const w of [a,b]){if(i%17===0)touch(w,'life-4',i%2?'poke':'gentle');tick(w);}
  assert.equal(serialize(a),serialize(b));
});
