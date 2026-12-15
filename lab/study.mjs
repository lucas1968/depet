import {world,tick} from './engine.mjs';
import {asGenesis,asTick} from './baseline.mjs';
import {makeStage} from './stage.mjs';
import {results} from './results.mjs';
const $=id=>document.getElementById(id);
let engines,states,renders,swap,elapsed,steps,running,stamp;
const full=['Genesis 001','Rhythm 002'];
function reset(randomize){
  if(randomize)swap=crypto.getRandomValues(new Uint8Array(1))[0]%2;
  engines=[{make:asGenesis,advance:asTick},{make:world,advance:tick}];
  if(swap)engines.reverse();
  states=engines.map(e=>e.make(Number($('seed').value),12));
  renders=[$('left'),$('right')].map(canvas=>makeStage(canvas,true));
  running=true;elapsed=0;steps=0;stamp=performance.now();
  $('aname').textContent=$('bname').textContent='';
  $('details').hidden=true;$('reveal').hidden=false;
  $('play').textContent='暂停';
}
$('play').onclick=()=>{
  if(steps>=60)return reset(false);
  running=!running;$('play').textContent=running?'暂停':'继续';
};
$('again').onclick=()=>reset(false);
$('seed').onchange=()=>reset(true);
$('reveal').onclick=()=>{
  $('details').hidden=false;$('reveal').hidden=true;
  $('aname').textContent=full[swap];$('bname').textContent=full[1-swap];
  $('key').textContent='A · '+full[swap]+'　 B · '+full[1-swap];
  $('details').scrollIntoView({block:'start'});
};
const {before,after,reductionPct,rows,distribution}=results;
$('summary').textContent='原版每 0.6 秒重新选动作。新版通常保持同一动作 3 至 6 步，疲劳或同伴离开可打断动作。平均切换次数由 '+before.perMinute.toFixed(2)+' 降至 '+after.perMinute.toFixed(2)+'，下降 '+reductionPct+'%。';
$('trade').textContent='总相遇次数由 '+before.encounters+' 增至 '+after.encounters+'，至少相遇两次的配对数从 '+before.repeated+' 降到 '+after.repeated+'。三个种群的配对数分开计数后相加。事后复核发现，各组见面最多的前三对合计占比从 '+(distribution.before.share*100).toFixed(2)+'% 降至 '+(distribution.after.share*100).toFixed(2)+'%。仅凭配对减少，无法断定社交更集中。';
$('night').textContent='新版白天休息占比 '+after.dayRestPct+'%，夜间为 '+after.nightRestPct+'%。这是程序设定的短周期节律。';
for(const row of rows){
  const tr=document.createElement('tr');
  for(const value of [row.seed,row.before.perMinute.toFixed(2),row.after.perMinute.toFixed(2),row.reductionPct+'%',row.after.activePct+'%']){
    const td=document.createElement('td');td.textContent=value;tr.append(td);
  }
  $('numbers').append(tr);
}
function frame(now){
  const delta=Math.max(0,now-stamp);
  if(delta>=31){
    stamp=now;
    if(!document.hidden&&running)elapsed=Math.min(36,elapsed+Math.min(100,delta)/1000);
    while(steps<Math.floor(elapsed*1000/600)){
      engines.forEach((e,i)=>e.advance(states[i]));steps++;
    }
    if(steps===60){running=false;$('play').textContent='再看一次';}
    $('progress').value=steps;
    $('status').textContent='Medusa · '+steps+' / 60 步';
    renders.forEach((r,i)=>r.render(states[i],states[i].agents[0],false,elapsed,null));
  }
  requestAnimationFrame(frame);
}
reset(true);requestAnimationFrame(frame);
