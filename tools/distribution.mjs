// Exploratory, added after seeing the contact counts. Has no effect on the decision gates.
import * as genesis from '../tests/fixtures/genesis.mjs';
import * as rhythm from '../src/engine.mjs';
function distribution(model){
  const rows=[42,97,7331].map(seed=>{
    const w=model.world(seed,12);
    for(let t=0;t<1200;t++)model.tick(w);
    const counts=w.agents.flatMap(a=>Object.entries(a.relationships)
      .filter(([id])=>a.id<id).map(([,rel])=>rel.encounters)).sort((a,b)=>b-a);
    const total=counts.reduce((a,b)=>a+b,0),topThree=counts.slice(0,3).reduce((a,b)=>a+b,0);
    return {seed,counts,total,topThree,share:topThree/total};
  });
  const total=rows.reduce((a,r)=>a+r.total,0),topThree=rows.reduce((a,r)=>a+r.topThree,0);
  return {rows,total,topThree,share:topThree/total};
}
console.log(JSON.stringify({before:distribution(genesis),after:distribution(rhythm)},null,2));
