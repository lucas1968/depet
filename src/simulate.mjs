import {world,tick,touch} from './engine.mjs';
const seed=Number(process.argv[2]??42), steps=Number(process.argv[3]??240), w=world(seed,12), counts={};
for(let i=0;i<steps;i++){tick(w);for(const a of w.agents)counts[a.action]=(counts[a.action]??0)+1;}
const summary={seed,steps,agents:w.agents.length,actions:counts,uniqueRelationships:w.agents.reduce((n,a)=>n+Object.keys(a.relationships).length,0)/2,encounters:w.agents.reduce((n,a)=>n+Object.values(a.relationships).reduce((s,r)=>s+r.encounters,0),0)/2,agentsSummary:w.agents.map(a=>({id:a.id,species:a.species,energy:+a.energy.toFixed(3),mood:+a.mood.toFixed(3),memory:a.memory.length}))};
console.log(JSON.stringify(summary,null,2));
