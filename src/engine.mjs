// Pure deterministic artificial-life simulation. One tick is one abstract time step.
export const clamp = x => Math.max(0, Math.min(1, x));
export const MEMORY_CAP = 64;
export const SPECIES = ['medusa','spore','ray','orb','moth','coral','wisp','urchin','larva','diatom','anemone','comet'];
export const ACTIONS = ['rest','wander','explore','socialize','retreat','observe'];
export function rand(w) { w.rng = (Math.imul(w.rng,1664525)+1013904223) >>> 0; return w.rng/4294967296; }
export function world(seed=42, count=6) {
  const w={version:1, tick:0, rng:seed>>>0, agents:[]};
  for(let i=0;i<count;i++) {
    const r=()=>rand(w), id=`life-${i+1}`;
    w.agents.push({id,species:SPECIES[i%SPECIES.length],visualSeed:Math.floor(r()*2**32), x:.18+r()*.64,y:.2+r()*.6, personality:{curiosity:r(), sociability:r(), sensitivity:r()}, energy:.5+r()*.4, mood:.5, novelty:.5, action:'observe', memory:[], relationships:{}, lastTouch:-999});
  } return w;
}
function remember(a,event) { a.memory.push(event); if(a.memory.length>MEMORY_CAP)a.memory.splice(0,a.memory.length-MEMORY_CAP); }
export const distance=(a,b)=>Math.hypot(a.x-b.x,a.y-b.y);
export function touch(w,id,kind='gentle') {
  const a=w.agents.find(a=>a.id===id); if(!a || !['gentle','poke'].includes(kind))return false;
  if(w.tick-a.lastTouch<2)return false;
  a.lastTouch=w.tick; a.mood=clamp(a.mood+(kind==='gentle'?.14-.05*a.personality.sensitivity:-.08-.1*a.personality.sensitivity));
  remember(a,{tick:w.tick,type:'touch',kind}); return true;
}
export function tick(w) {
  w.tick++;
  const previous=w.agents.map(a=>({id:a.id,x:a.x,y:a.y}));
  for(const a of w.agents) {
    const p=a.personality, self=previous.find(b=>b.id===a.id);
    const nearest=previous.filter(b=>b.id!==a.id).sort((b,c)=>distance(self,b)-distance(self,c))[0];
    const near=nearest&&distance(self,nearest)<.22;
    const scores=[['rest',(1-a.energy)*1.7],['wander',.3+.5*p.curiosity],['explore',.25+p.curiosity*(1-a.novelty)],['socialize',near?1.18*p.sociability+.15*(1-a.mood):-.5],['retreat',near?.9*(1-p.sociability)+.35*p.sensitivity*(1-a.mood):-.5],['observe',.38+.28*p.sensitivity]];
    a.action=scores.map(([k,v])=>[k,v+rand(w)*.38]).sort((b,c)=>c[1]-b[1])[0][0];
    const move=(dx,dy)=>{a.x=Math.max(.04,Math.min(.96,a.x+dx));a.y=Math.max(.04,Math.min(.96,a.y+dy));};
    if(a.action==='rest') a.energy=clamp(a.energy+.055);
    else {a.energy=clamp(a.energy-.012); if(a.action==='wander'||a.action==='explore') {const angle=rand(w)*2*Math.PI;move(Math.cos(angle)*.035,Math.sin(angle)*.035);} if(near&&['socialize','retreat'].includes(a.action)){const sign=a.action==='socialize'?1:-1;move((nearest.x-self.x)*.12*sign,(nearest.y-self.y)*.12*sign);} }
    a.novelty=clamp(a.novelty+(a.action==='explore'?.05:-.012));
    a.mood=clamp(a.mood+(.5-a.mood)*.025+(a.action==='explore'?.008:0)-(a.energy<.2?.01:0));
  }
  // In-process transport substitute. Social exchange is reciprocal and proximity limited.
  for(let i=0;i<w.agents.length;i++)for(let j=i+1;j<w.agents.length;j++){
    const a=w.agents[i],b=w.agents[j];
    if(distance(a,b)>.18||!(a.action==='socialize'||b.action==='socialize')||a.action==='retreat'||b.action==='retreat')continue;
    const last=a.relationships[b.id]?.lastTick??-999; if(w.tick-last<12)continue;
    for(const [x,y] of [[a,b],[b,a]]){const old=x.relationships[y.id];x.relationships[y.id]={affinity:clamp((old?.affinity??0)+.08), encounters:(old?.encounters??0)+1,lastTick:w.tick};x.mood=clamp(x.mood+.035*x.personality.sociability);remember(x,{tick:w.tick,type:'encounter',peer:y.id});}
  } return w;
}
export const serialize=w=>JSON.stringify(w);
export function restore(raw){
  const w=JSON.parse(raw); const finite=(v,min=0,max=1)=>typeof v==='number'&&Number.isFinite(v)&&v>=min&&v<=max;
  const int=(v,min=0,max=Number.MAX_SAFE_INTEGER)=>Number.isInteger(v)&&v>=min&&v<=max;
  const fail=()=>{throw new Error('Invalid or unsupported DEPET save');};
  if(!w||w.version!==1||!int(w.tick)||!int(w.rng,0,4294967295)||!Array.isArray(w.agents)||w.agents.length<1||w.agents.length>64)fail();
  const ids=new Set(w.agents.map(a=>a?.id));if(ids.size!==w.agents.length)fail();
  for(const a of w.agents){
    if(!a||typeof a.id!=='string'||!/^life-\d+$/.test(a.id)||!SPECIES.includes(a.species)||!int(a.visualSeed,0,4294967295)||!['x','y','energy','mood','novelty'].every(k=>finite(a[k]))||!['curiosity','sociability','sensitivity'].every(k=>finite(a.personality?.[k]))||!ACTIONS.includes(a.action)||!int(a.lastTouch,-999,w.tick)||!Array.isArray(a.memory)||a.memory.length>MEMORY_CAP||!a.relationships||typeof a.relationships!=='object'||Array.isArray(a.relationships))fail();
    for(const m of a.memory){if(!m||!int(m.tick,0,w.tick)||!(m.type==='touch'&&['gentle','poke'].includes(m.kind)||m.type==='encounter'&&ids.has(m.peer)&&m.peer!==a.id))fail();}
    for(const [id,r] of Object.entries(a.relationships)){if(!ids.has(id)||id===a.id||!r||!finite(r.affinity)||!int(r.encounters,1)||!int(r.lastTick,0,w.tick))fail();}
  } return w;
}
