import {tick,touch,restore,serialize,isNight} from './engine.mjs';
import {draw} from './visual.mjs';
import {openVault} from './storage.mjs';
import {makeStage} from './stage.mjs';

const $=id=>document.getElementById(id);
const vault=openVault(()=>window.localStorage);
const stage=makeStage($('habitat'));
const capital=s=>s[0].toUpperCase()+s.slice(1);
const pad=x=>String(x).padStart(2,'0');
const species=a=>capital(a.species);
const actions={rest:'Sleeping',observe:'Watching',socialize:'Making contact',retreat:'Taking space',wander:'Drifting',explore:'Exploring'};
const day=$('dayIcon').getAttribute('d'),moon='M20 16A9 9 0 0 1 8 4 9 9 0 1 0 20 16Z';
let w=vault.initial,selected=w.agents[0].id,paused=false,society=false,feedback=null;
let pending=null,backup=null,press=null,elapsed=0,lastFrame=0;
function agent(id=selected){return w.agents.find(a=>a.id===id);}
function saved(){
  $('warning').textContent=vault.warning;
  $('state').textContent=vault.warning?'Temporary':'Saved locally';
  $('local').classList.toggle('temporary',!!vault.warning);
  $('import').disabled=!!vault.warning;
}
function changeView(group){
  society=group;
  $('closeup').setAttribute('aria-pressed',String(!group));
  $('society').setAttribute('aria-pressed',String(group));
  $('habitat').setAttribute('aria-label',group?'Choose a nearby pet. Use arrows to select, Enter to visit.':'Touch your companion. Press Enter to interact.');
  feedback=null;refresh();
}
function refresh(){
  const a=agent();
  $('name').textContent=species(a);
  $('activity').textContent=paused?'Paused':actions[a.action];
  $('hint').textContent=society?'Tap a pet to visit · Simulated proximity':'Tap to pet · Hold to poke';
  $('dayIcon').setAttribute('d',isNight(w.tick)?moon:day);
  const hour=(6+Math.floor(w.tick%240/10))%24;
  $('clock').textContent='DAY '+pad(Math.floor(w.tick/240)+1)+' · '+pad(hour)+':'+pad(w.tick%10*6);
  for(const id of ['prev','next'])$(id).disabled=w.agents.length===1;
  const label=paused?'Resume':'Pause';
  $('pause').setAttribute('aria-label',label);$('pause').title=label;
  $('pauseIcon').setAttribute('d',paused?'M6 4l14 8-14 8z':'M7 5h3v14H7zm7 0h3v14h-3z');
  saved();
}
function cycle(step){
  const at=w.agents.indexOf(agent());
  selected=w.agents[(at+step+w.agents.length)%w.agents.length].id;
  feedback=null;refresh();
}
function gesture(kind){
  const recorded=touch(w,selected,kind);
  if(recorded)vault.persist(w);
  feedback={id:selected,kind,age:0};
  refresh();
  if(!recorded)$('hint').textContent=paused?'Resume to record another touch':'A moment to settle…';
}
$('pause').onclick=()=>{paused=!paused;vault.persist(w);refresh();};
$('prev').onclick=()=>cycle(-1);
$('next').onclick=()=>cycle(1);
$('society').onclick=()=>changeView(true);
$('closeup').onclick=()=>changeView(false);
$('habitat').addEventListener('pointerdown',e=>{
  if(!e.isPrimary||e.button!==0)return;
  e.preventDefault();e.currentTarget.setPointerCapture(e.pointerId);
  press={id:e.pointerId,t:performance.now(),target:stage.pick(e.clientX,e.clientY),x:e.clientX,y:e.clientY};
});
$('habitat').addEventListener('pointercancel',()=>{press=null;});
$('habitat').addEventListener('pointerup',e=>{
  if(!press||press.id!==e.pointerId)return;
  const p=press;press=null;
  if(society){
    if(p.target){selected=p.target;changeView(false);}
    return;
  }
  const stroke=Math.hypot(e.clientX-p.x,e.clientY-p.y);
  gesture(performance.now()-p.t>500&&stroke<14?'poke':'gentle');
});
$('habitat').oncontextmenu=e=>e.preventDefault();
document.addEventListener('keydown',e=>{
  if($('book').open||e.ctrlKey||e.altKey||e.metaKey)return;
  if(e.key==='ArrowRight'||e.key==='ArrowLeft'){e.preventDefault();cycle(e.key==='ArrowRight'?1:-1);}
  if((e.key==='Enter'||e.key===' ')&&e.target.tagName!=='BUTTON'){
    e.preventDefault();if(e.repeat)return;
    if(society)changeView(false);else gesture(e.shiftKey?'poke':'gentle');
  }
});
function textNode(tag,txt){
  const n=document.createElement(tag);n.textContent=txt;return n;
}
function lines(id,list,empty){
  const parent=$(id);parent.replaceChildren();
  if(!list.length){parent.append(textNode('p',empty));return;}
  for(const [title,sub] of list){
    const row=document.createElement('div');row.className='line';
    row.append(textNode('span',title),textNode('span',sub));parent.append(row);
  }
}
function journal(){
  const a=agent(),p=a.personality;
  $('life').textContent=species(a);
  $('identity').textContent=a.id.toUpperCase()+' · '+a.visualSeed;
  $('trait').textContent=[p.curiosity>.6?'Curious':p.curiosity<.34?'Cautious':'Watchful',p.sociability>.6?'sociable':p.sociability<.4?'solitary':'selective',p.sensitivity>.6?'sensitive':'steady'].join(' · ');
  const brush=$('portrait').getContext('2d');brush.clearRect(0,0,106,106);draw(brush,a,53,53,126,1);
  $('meters').replaceChildren();
  for(const [key,value] of [['Energy',a.energy],['Mood',a.mood],['Trust',a.trust]]){
    const wrap=textNode('div',key),meter=document.createElement('meter');
    meter.value=value;meter.setAttribute('aria-label',key);
    wrap.append(textNode('span',Math.round(100*value)+'%'),meter);$('meters').append(wrap);
  }
  const peers=Object.entries(a.relationships).sort(([,b],[,c])=>c.affinity-b.affinity);
  $('peerCount').textContent=peers.length+' / '+(w.agents.length-1)+' met';
  lines('bonds',peers.map(([id,r])=>[species(agent(id)),r.encounters+'× · '+Math.round(100*r.affinity)+'% bond']),'No encounters yet. Give them time to meet.');
  $('tick').textContent='Tick '+w.tick;
  lines('events',a.memory.slice(-6).reverse().map(m=>[m.type==='touch'?(m.kind==='gentle'?'Gentle touch':'Poke'):'Met '+species(agent(m.peer)),'T'+m.tick]),'Touch your pet to create its first memory.');
}
function clearImport(){
  pending=null;$('file').value='';$('confirm').hidden=true;$('message').textContent='';
}
$('journal').onclick=()=>{
  clearImport();journal();$('book').showModal();$('book').scrollTop=0;
};
$('book').addEventListener('close',clearImport);
$('book').onclick=e=>{if(e.clientX<$('book').getBoundingClientRect().left)$('book').close();};
$('close').onclick=()=>$('book').close();
function downloadArchive(raw,label){
  const url=URL.createObjectURL(new Blob([raw],{type:'application/json'}));
  const link=document.createElement('a');link.href=url;link.download='DEPET-'+label+'.json';
  document.body.append(link);link.click();link.remove();
  setTimeout(()=>URL.revokeObjectURL(url),3000);
}
$('export').onclick=()=>downloadArchive(serialize(w),'T'+w.tick);
$('import').onclick=()=>{clearImport();$('file').click();};
$('file').onchange=async()=>{
  const f=$('file').files?.[0];if(!f)return;
  try{
    if(f.size>1000000)throw Error();
    const raw=await f.text(),next=restore(raw);
    if(!$('book').open)return;
    pending=raw;
    $('prompt').textContent='Restore '+next.agents.length+' lifeforms at tick '+next.tick+'? The current habitat will be backed up on this device.';
    $('confirm').hidden=false;$('accept').focus();
  }catch{clearImport();$('message').textContent='Invalid DEPET archive. Nothing changed.';}
};
$('cancel').onclick=clearImport;
$('accept').onclick=()=>{
  if(!pending)return;
  try{
    const result=vault.replace(pending,w);
    backup=serialize(w);w=result.next;selected=w.agents[0].id;elapsed=0;feedback=null;
    clearImport();changeView(false);journal();
    $('message').textContent='Restored at tick '+w.tick+'. Previous habitat backed up locally.';
    $('backup').hidden=false;
  }catch(error){clearImport();$('message').textContent=error.message;saved();}
};
$('backup').onclick=()=>{if(backup)downloadArchive(backup,'prior-habitat');};
function frame(ms){
  if(ms-lastFrame>=1000/32||lastFrame===0){
    const dt=lastFrame?Math.min((ms-lastFrame)/1000,.1):0;
    lastFrame=ms;
    if(!paused&&!document.hidden&&!$('book').open)elapsed+=dt;
    if(feedback){feedback.age+=dt;if(feedback.age>1.18){feedback=null;refresh();}}
    if(!document.hidden)stage.render(w,agent(),society,elapsed,feedback);
  }
  requestAnimationFrame(frame);
}
document.addEventListener('visibilitychange',()=>{if(document.hidden){vault.persist(w);saved();}});
setInterval(()=>{
  if(paused||document.hidden||$('book').open)return;
  tick(w);vault.persist(w);refresh();
},600);
vault.persist(w);refresh();requestAnimationFrame(frame);
