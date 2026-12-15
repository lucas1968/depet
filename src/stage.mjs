import {draw,hue} from './visual.mjs';
import {distance,isNight} from './engine.mjs';
import {createSea} from './sea.mjs';

const clampTo=(x,a,b)=>Math.max(a,Math.min(b,x));
export function fieldLayout(agents,width,height){
  const radius=Math.max(15,Math.min(38,Math.sqrt(width*height/agents.length)*.23));
  const points=agents.map(a=>({id:a.id,x:radius+a.x*(width-2*radius),y:radius+a.y*(height-2*radius)}));
  // Resolve drawing overlap only. Physical distance, choices and connections use world positions.
  for(let pass=0;pass<15;pass++) for(let i=0;i<points.length;i++) for(let j=i+1;j<points.length;j++){
    const a=points[i],b=points[j],dx=b.x-a.x,dy=b.y-a.y,d=Math.hypot(dx,dy);
    if(d>=radius*2.16)continue;
    const push=radius*1.08-d/2;
    const ux=d?dx/d:Math.sin(j*5),uy=d?dy/d:Math.cos(j*5);
    for(const [p,s] of [[a,-1],[b,1]]){
      p.x=clampTo(p.x+s*push*ux,radius,width-radius);
      p.y=clampTo(p.y+s*push*uy,radius,height-radius);
    }
  }
  return {points,radius};
}
function halo(ctx,x,y,r,hue,opacity){
  const g=ctx.createRadialGradient(x,y,0,x,y,r);
  g.addColorStop(0,`hsla(${hue},90%,59%,${opacity})`);
  g.addColorStop(.62,`hsla(${hue},94%,54%,${opacity*.25})`);
  g.addColorStop(1,`hsla(${hue},88%,56%,0)`);
  ctx.fillStyle=g;ctx.fillRect(x-r,y-r,r*2,r*2);
}
// Reserve the outside 40 cells in either direction, including touch expansion.
export function project(width,room,poseX,poseY,boost=0){
  const span=Math.min(width*1.05,room*1.08,585)*(1+boost*.049);
  const pad=Math.ceil(span*40/96)+2;
  const dx=Math.max(0,width/2-pad),dy=Math.max(0,room/2-pad);
  return {span,dx:clampTo(poseX,-dx,dx),dy:clampTo(poseY,-dy,dy)};
}
export function makeStage(canvas,framed=false){
  const ctx=canvas.getContext('2d'),sea=createSea(),memory=new Map();
  let hits=[],lastTime=0;
  const reduced=window.matchMedia('(prefers-reduced-motion: reduce)');
  function render(w,focus,society,time,feedback){
    const W=canvas.clientWidth,H=canvas.clientHeight;
    if(!W||!H)return;
    const ratio=Math.min(2,window.devicePixelRatio||1);
    if(canvas.width!==Math.round(W*ratio)||canvas.height!==Math.round(H*ratio)){
      canvas.width=Math.round(W*ratio);canvas.height=Math.round(H*ratio);
    }
    ctx.setTransform(ratio,0,0,ratio,0,0);
    const quiet=reduced.matches,t=quiet?0:time;
    sea(ctx,W,H,t,isNight(w.tick));
    const top=framed?39:W<620?134:89,bottom=framed?15:W<620?184:146;
    const room=Math.max(130,H-top-bottom),center=top+room*.5;
    const dt=Math.min(.09,Math.max(0,time-lastTime));lastTime=time;
    const impact=feedback&&feedback.id===focus.id&&feedback.age<1.18?feedback:null;
    const strength=impact?Math.sin(impact.age*Math.PI/1.18):0;
    hits=[];
    if(society){
      ctx.fillStyle='rgba(1,11,25,.32)';ctx.fillRect(0,0,W,H);
      const pad=W<620?12:Math.max(40,W*.1),usable=room+22;
      const {points,radius}=fieldLayout(w.agents,W-2*pad,usable);
      for(const p of points){p.x+=pad;p.y+=top-8;}
      for(let i=0;i<points.length;i++)for(let j=i+1;j<points.length;j++){
        const a=w.agents[i],b=w.agents[j],rel=a.relationships[b.id];
        if(!rel||distance(a,b)>.22)continue;
        const u=points[i],v=points[j];
        ctx.strokeStyle='rgba(139,250,224,'+(.23+rel.affinity*.48)+')';
        ctx.beginPath();ctx.moveTo(u.x,u.y);ctx.lineTo(v.x,v.y);ctx.stroke();
        const p=(t*.65+i*.31)%1;
        ctx.fillStyle='#a5ffea';ctx.fillRect(u.x+(v.x-u.x)*p-1,u.y+(v.y-u.y)*p-1,3,3);
      }
      for(const [i,a] of w.agents.entries()){
        const {x,y}=points[i],selected=a.id===focus.id;
        hits.push({x,y,id:a.id,r:Math.max(23,radius*1.2)});
        halo(ctx,x,y,radius*1.8,hue(a),.25);
        if(selected){
          ctx.strokeStyle='#d8fff6';ctx.lineWidth=1.4;ctx.setLineDash([3,5]);
          ctx.beginPath();ctx.arc(x,y,radius*1.08,0,Math.PI*2);ctx.stroke();ctx.setLineDash([]);
        }
        draw(ctx,a,x,y,radius*2.85,t*(a.action==='rest'?.23:1));
      }
      return;
    }
    const a=focus,rest=a.action==='rest';
    let pose=memory.get(a.id);
    if(!pose){pose={x:0,y:0,t:0};memory.set(a.id,pose);}
    const tempo={wander:1.05,explore:1.36,retreat:1.55,rest:.32,socialize:1.2,observe:.72}[a.action];
    pose.t+=dt*tempo;
    const {span}=project(W,room,0,0);
    const drift=Math.min(W*.135,span*.32);
    const destX=quiet?0:drift*((a.x-.5)*1.15+.28*Math.sin(t*.64));
    const destY=quiet?0:span*((rest?.047:0)+(a.y-.5)*.088+Math.sin(pose.t*1.74)*.034);
    const ease=1-Math.exp(-dt*2);
    pose.x+=(destX-pose.x)*ease;pose.y+=(destY-pose.y)*ease;
    const bump=quiet?0:(impact?.kind==='poke'?1:-1)*span*.055*strength;
    const pt=project(W,room,pose.x,pose.y+bump,quiet?0:strength);
    const x=W/2+pt.dx,y=center+pt.dy;
    hits.push({x,y,id:a.id,r:span*.39});
    halo(ctx,x,y-span*.055,span*.59,hue(a),.25+.24*strength);
    if(impact&&!quiet){
      const v=impact.age/1.18;
      for(let i=0;i<14;i++){
        const angle=i*2.4,r=(.24+v*.25+(i%4)*.026)*span;
        const sx=x+Math.sin(angle)*r,sy=y+Math.cos(angle)*r*.8-v*span*.17;
        ctx.fillStyle=impact.kind==='gentle'?'#ffe6ad':'#affaff';
        ctx.globalAlpha=strength;
        const k=i%3+1;
        ctx.fillRect(sx-k,sy,k*2+2,2);ctx.fillRect(sx,sy-k-1,2,k*2+4);
      }
      ctx.globalAlpha=1;
    }
    draw(ctx,a,x,y,pt.span,quiet?0:pose.t,impact?.kind);
  }
  return {render,pick(x,y){
    const r=canvas.getBoundingClientRect();
    const d=p=>Math.hypot(x-r.left-p.x,y-r.top-p.y);
    return [...hits].sort((a,b)=>d(a)-d(b)).find(p=>d(p)<=p.r)?.id;
  }};
}
