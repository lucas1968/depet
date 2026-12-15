import {world,tick} from './engine.mjs';
const seed=Number(process.argv[2]??42),steps=Number(process.argv[3]??240);
if(!Number.isSafeInteger(seed)||seed<0||seed>0xffffffff||!Number.isSafeInteger(steps)||steps<1||steps>100000){
  throw RangeError('Use a uint32 seed and 1 to 100000 ticks.');
}
const w=world(seed,12),counts={};
for(let i=0;i<steps;i++){
  tick(w);
  for(const a of w.agents)counts[a.action]=(counts[a.action]??0)+1;
}
const pairs=w.agents.flatMap(a=>Object.entries(a.relationships).filter(([id])=>a.id<id).map(([,r])=>r));
console.log(JSON.stringify({
  seed,steps,agents:w.agents.length,actions:counts,uniqueRelationships:pairs.length,
  encounters:pairs.reduce((n,r)=>n+r.encounters,0),
  agentsSummary:w.agents.map(a=>({id:a.id,species:a.species,energy:+a.energy.toFixed(3),mood:+a.mood.toFixed(3),memory:a.memory.length}))
},null,2));
