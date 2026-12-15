// External observer. The candidate never receives a score or the schedule.
import {createHash} from 'node:crypto';
import {readFileSync} from 'node:fs';
import {isDeepStrictEqual} from 'node:util';
import * as control from '../tests/fixtures/genesis.mjs';
import * as candidate from '../src/engine.mjs';
const hash=s=>createHash('sha256').update(s).digest('hex');
const fileHash=path=>hash(readFileSync(new URL('../'+path,import.meta.url)));
const locks={
 'tests/fixtures/genesis.mjs':'be7ea3dc2668be275ced3a4797f3933d1007c4454d8bc0ef0ca1f971e2079fe0',
 'tests/engine.test.mjs':'7f3d0e55ea9cbd374b6dd0c8abaa4061beaa9b55cce474bf4481f1387a0cdd05',
 'CONSTITUTION.md':'63f278710ddddb5deca69937591dbf6377b91e67490bbf744f3b066d44151efa',
 'docs/EXPERIMENT-002.md':'9e654811e2ead5d2f2e8e571d985893e9cd39c2541691d63206ef3d6f059922b'
};
for(const [path,digest] of Object.entries(locks))if(fileHash(path)!==digest)throw Error('Changed fixed input '+path);
const steps=1200,size=12,seeds=[42,97,7331],unit=v=>Number.isFinite(v)&&v>=0&&v<=1;
const pct=x=>Math.round(x*10000)/100;
function measure(sim,seed){
  const w=sim.world(seed,size);
  const last=[],counts={},rest=[0,0],n=[0,0];
  let bounded=true,reciprocal=true,checkpoint,switches=0,idle=0,bouts=0,maxMemory=0;
  for(let t=1;t<=steps;t++){
    sim.tick(w);
    if(t===601) checkpoint=sim.serialize(w);
    const phase=t%240>=120 ? 1 : 0;
    for(const [i,a] of w.agents.entries()){
      n[phase]++;
      if(a.action==='rest')rest[phase]++;
      if(t>1&&last[i]!==a.action)switches++;
      if(['observe','rest'].includes(a.action)){
        idle++;
        if(last[i]!==a.action)bouts++;
      }
      counts[a.action]=(counts[a.action]??0)+1;
      last[i]=a.action;
      maxMemory=Math.max(maxMemory,a.memory.length);
      bounded &&= [a.energy,a.mood,a.novelty,a.x,a.y,a.trust??.5,...Object.values(a.personality)].every(unit)&&a.memory.length<=64;
      for(const [id,bond] of Object.entries(a.relationships)){
        bounded &&= unit(bond.affinity)&&bond.lastTick<=t;
        const back=w.agents.find(b=>b.id===id)?.relationships[a.id];
        reciprocal &&= back?.encounters===bond.encounters&&back?.lastTick===bond.lastTick&&back?.affinity===bond.affinity;
      }
    }
  }
  const pairs=w.agents.flatMap(a=>Object.entries(a.relationships).filter(([id])=>a.id<id).map(([,r])=>r));
  const bytes=sim.serialize(w);
  function replay(copy){
    while(copy.tick<steps)sim.tick(copy);
    return sim.serialize(copy)===bytes;
  }
  return {switches,perMinute:switches/(size*steps/100),idleMeanTicks:idle/bouts,activePct:pct(1-idle/(steps*size)),counts,
    pairs:pairs.length,repeated:pairs.filter(r=>r.encounters>1).length,encounters:pairs.reduce((s,r)=>s+r.encounters,0),
    restDay:rest[0],restNight:rest[1],perPhase:n[0],maxMemory,bounded,reciprocal,
    replay:replay(sim.world(seed,size)),resume:replay(sim.restore(checkpoint)),sha256:hash(bytes)};
}
const rows=seeds.map(seed=>{
  const a=control.world(seed,size).agents;
  const b=candidate.world(seed,size).agents.map(({heading,remaining,trust,...old})=>old);
  const before=measure(control,seed),after=measure(candidate,seed),delta=1-after.switches/before.switches;
  const gates={
    matchedInitialState:isDeepStrictEqual(a,b),
    switches:delta>=.4&&delta<=.9,
    active:after.activePct>=40&&Object.keys(after.counts).length>=5,
    society:after.pairs>=6&&after.repeated>0,
    invariants:[before,after].every(r=>r.bounded&&r.reciprocal&&r.replay&&r.resume)
  };
  return {seed,before,after,reductionPct:pct(delta),gates};
});
function pool(which){
  const total=k=>rows.reduce((a,b)=>a+b[which][k],0);
  return {perMinute:total('switches')/(size*steps*rows.length/100),dayRestPct:pct(total('restDay')/total('perPhase')),
    nightRestPct:pct(total('restNight')/total('perPhase')),encounters:total('encounters'),repeated:total('repeated')};
}
const before=pool('before'),after=pool('after');
const passed=rows.every(r=>Object.values(r.gates).every(Boolean))&&after.nightRestPct>after.dayRestPct;
console.log(JSON.stringify({experiment:'002',control:locks['tests/fixtures/genesis.mjs'],candidate:fileHash('src/engine.mjs'),
  size,steps,msPerTick:600,resumeAt:601,rows,before,after,reductionPct:pct(1-after.perMinute/before.perMinute),simulationPassed:passed},null,2));
if(!passed)process.exitCode=1;
