// Simulation time and random state live entirely inside the snapshot.
export const clamp = v => Math.max(0,Math.min(1,v));
export const MEMORY_CAP = 64;
export const SPECIES = ['medusa','spore','ray','orb','moth','coral','wisp','urchin','larva','diatom','anemone','comet'];
export const ACTIONS = ['rest','wander','explore','socialize','retreat','observe'];
export const isNight = tick => tick % 240 >= 120;
export const distance = (a,b) => Math.hypot(a.x-b.x,a.y-b.y);
export function rand(w){
  w.rng = (Math.imul(w.rng,1664525)+1013904223) >>> 0;
  return w.rng/4294967296;
}
function motion(a){
  return Object.assign(a,{remaining:0, heading:a.visualSeed%628/100, trust:0.5});
}
export function world(seed=42,count=6){
  if(!Number.isInteger(count)||count<1||count>64||!Number.isSafeInteger(seed)) throw new RangeError('Invalid seed or population');
  const w={version:1,rhythm:1,tick:0,rng:seed>>>0,agents:[]};
  const r=()=>rand(w);
  for(let i=0;i<count;i++){
    // Draw order fixed to reproduce exactly the initial populations from 001.
    w.agents.push(motion({id:'life-'+(i+1), species:SPECIES[i%SPECIES.length],visualSeed:Math.floor(r()*2**32),
      x:.18+r()*.64,y:.2+r()*.6,personality:{curiosity:r(),sociability:r(),sensitivity:r()},
      energy:.5+r()*.4,mood:.5,novelty:.5,action:'observe',memory:[],relationships:{},lastTouch:-999}));
  }
  return w;
}
function remember(a,event){
  a.memory.push(event);
  if(a.memory.length>MEMORY_CAP) a.memory.shift();
}
export function touch(w,id,kind='gentle'){
  const a=w.agents.find(x=>x.id===id);
  if(!a||!['gentle','poke'].includes(kind)||w.tick-a.lastTouch<2) return false;
  const gentle=kind==='gentle';
  a.lastTouch=w.tick;
  a.mood=clamp(a.mood+(gentle ? .14-.05*a.personality.sensitivity : -.08-.10*a.personality.sensitivity));
  // A slow local trace survives eviction from the episodic ring. Never sent to peers.
  a.trust=clamp(a.trust+(gentle ? .08*(1-a.trust) : -.14*a.trust));
  a.remaining=0;
  remember(a,{tick:w.tick,type:'touch',kind});
  return true;
}
function choose(w,a,peer){
  const p=a.personality;
  const familiar=peer ? a.relationships[peer.id]?.affinity??0 : 0;
  const night=isNight(w.tick);
  const comfort=w.tick-a.lastTouch<8 ? a.trust-.5 : 0;
  const scores=[
    (1-a.energy)*1.7+(night ? .24 : 0),
    .3+.5*p.curiosity,
    .25+p.curiosity*(1-a.novelty),
    peer ? 1.18*p.sociability+.15*(1-a.mood)+.41*familiar+.3*comfort : -1,
    peer ? .9*(1-p.sociability)+.35*p.sensitivity*(1-a.mood)-.32*familiar-.3*comfort : -1,
    .38+.28*p.sensitivity
  ];
  let best=-Infinity;
  for(const [i,score] of scores.entries()){
    const value=score+rand(w)*.38;
    if(value>best){a.action=ACTIONS[i];best=value;}
  }
  if(a.energy<.11) a.action='rest';
  a.remaining=3+Math.floor(rand(w)*4)+(a.action==='rest'&&night ? 2 : 0);
  if(a.action==='explore'||a.action==='wander') a.heading=rand(w)*2*Math.PI;
}
function advance(w,a,self,peer){
  const near=peer&&distance(self,peer)<.22 ? peer : null;
  const outOfRange=!near&&['socialize','retreat'].includes(a.action);
  if(!a.remaining||outOfRange||(a.energy<.11&&a.action!=='rest')) choose(w,a,near);
  a.remaining--;
  if(a.action==='rest'){
    a.energy=clamp(a.energy+(isNight(w.tick) ? .036 : .06));
  }else{
    a.energy=clamp(a.energy-.012);
    let dx=0,dy=0;
    if(a.action==='wander'||a.action==='explore'){
      const stride=a.action==='explore' ? .027 : .016;
      dx=Math.cos(a.heading)*stride;
      dy=Math.sin(a.heading)*stride;
      if(a.x+dx<.04||a.x+dx>.96||a.y+dy<.04||a.y+dy>.96) a.remaining=0;
    }else if(near&&['socialize','retreat'].includes(a.action)){
      // Keep a little personal space, even when both agents approach.
      const sign=a.action==='socialize' ? (distance(self,near)>.095 ? 1 : 0) : -1;
      dx=(near.x-self.x)*.12*sign;
      dy=(near.y-self.y)*.12*sign;
    }
    a.x=Math.max(.04,Math.min(.96,a.x+dx));
    a.y=Math.max(.04,Math.min(.96,a.y+dy));
  }
  a.novelty=clamp(a.novelty+(a.action==='explore' ? .05 : -.012));
  a.mood=clamp(a.mood+(.5-a.mood)*.025+(a.action==='explore' ? .008 : 0)-(a.energy<.2 ? .01 : 0));
}
// In-process encounter boundary. The only transferable event is a simulation ID.
function exchange(w,a,b){
  const last=a.relationships[b.id]?.lastTick??-999;
  if(distance(a,b)>.18){
    if(w.tick-last>24&&a.relationships[b.id]){
      for(const rel of [a.relationships[b.id],b.relationships[a.id]]) rel.affinity*=.996;
    }
    return;
  }
  if(w.tick-last<12||!(a.action==='socialize'||b.action==='socialize')||a.action==='retreat'||b.action==='retreat')return;
  for(const [x,y] of [[a,b],[b,a]]){
    const old=x.relationships[y.id];
    x.relationships[y.id]={affinity:clamp((old?.affinity??0)+.08),encounters:(old?.encounters??0)+1,lastTick:w.tick};
    x.mood=clamp(x.mood+.035*x.personality.sociability);
    remember(x,{tick:w.tick,type:'encounter',peer:y.id});
  }
}
export function tick(w){
  w.tick++;
  const positions=w.agents.map(({id,x,y})=>({id,x,y}));
  for(const [i,a] of w.agents.entries()){
    const self=positions[i];
    let peer,min=.22;
    for(const other of positions){
      if(self===other)continue;
      const d=distance(self,other);
      if(d<min){peer=other;min=d;}
    }
    advance(w,a,self,peer);
  }
  for(let i=0;i<w.agents.length;i++) for(let j=i+1;j<w.agents.length;j++) exchange(w,w.agents[i],w.agents[j]);
  return w;
}
export const serialize=w=>JSON.stringify(w);
const record=o=>o!==null&&typeof o==='object'&&!Array.isArray(o);
const int=(n,min=0,max=Number.MAX_SAFE_INTEGER)=>Number.isSafeInteger(n)&&n>=min&&n<=max;
const unit=n=>Number.isFinite(n)&&n>=0&&n<=1;
const check=ok=>{if(!ok)throw new Error('Invalid or unsupported DEPET save');};
function fields(o,names){
  const keys=names.split(' ');
  check(record(o)&&Object.keys(o).length===keys.length&&keys.every(k=>Object.hasOwn(o,k)));
}
export function restore(raw){
  check(typeof raw==='string'&&raw.length<=1_000_000);
  const w=JSON.parse(raw);
  check(record(w)&&w.version===1&&int(w.tick,0,1e12)&&int(w.rng,0,4294967295));
  const legacy=!Object.hasOwn(w,'rhythm');
  fields(w,'version tick rng agents'+(legacy?'':' rhythm'));
  check((legacy||w.rhythm===1)&&Array.isArray(w.agents)&&int(w.agents.length,1,64));
  const byId=new Map(w.agents.map(a=>[a?.id,a]));
  check(byId.size===w.agents.length);
  for(const a of w.agents){
    fields(a,'id species visualSeed x y personality energy mood novelty action memory relationships lastTouch'+(legacy?'':' remaining heading trust'));
    check(typeof a.id==='string'&&/^life-[1-9][0-9]?$/.test(a.id)&&SPECIES.includes(a.species)&&int(a.visualSeed,0,4294967295));
    fields(a.personality,'curiosity sociability sensitivity');
    check(['x','y','energy','mood','novelty'].every(k=>unit(a[k]))&&Object.values(a.personality).every(unit));
    check(ACTIONS.includes(a.action)&&(a.lastTouch===-999||int(a.lastTouch,0,w.tick)));
    check(Array.isArray(a.memory)&&a.memory.length<=MEMORY_CAP&&record(a.relationships));
    if(legacy) motion(a);
    check(int(a.remaining,0,7)&&Number.isFinite(a.heading)&&a.heading>=0&&a.heading<=2*Math.PI&&unit(a.trust));
    let last=0,recent=-999;
    for(const m of a.memory){
      check(record(m)&&int(m.tick,last,w.tick));
      last=m.tick;
      if(m.type==='touch'){
        fields(m,'type tick kind');
        check(['gentle','poke'].includes(m.kind)&&m.tick-recent>=2);
        recent=m.tick;
      }else{
        fields(m,'type tick peer');
        check(m.type==='encounter'&&byId.has(m.peer)&&m.peer!==a.id&&a.relationships[m.peer]?.lastTick>=m.tick);
      }
    }
    check(recent===-999||recent===a.lastTouch);
    for(const [id,r] of Object.entries(a.relationships)){
      fields(r,'affinity encounters lastTick');
      const other=byId.get(id)?.relationships?.[a.id];
      check(id!==a.id&&unit(r.affinity)&&int(r.encounters,1,w.tick+1)&&int(r.lastTick,0,w.tick));
      check(other&&other.encounters===r.encounters&&other.affinity===r.affinity&&other.lastTick===r.lastTick);
    }
  }
  if(legacy) w.rhythm=1;
  return w;
}
