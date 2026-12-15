// Low-resolution, layered seabed. Rebuild only when viewport dimensions change.
function stream(seed){
  return ()=>((seed=(Math.imul(seed,1664525)+1013904223)>>>0)/4294967296);
}
function environment(w,h){
  const img=document.createElement('canvas');
  img.width=w;img.height=h;
  const ctx=img.getContext('2d'),random=stream(53525);
  const {floor,sin,cos,abs,pow}=Math;
  function rect(x,y,a,b,color){
    ctx.fillStyle=color;ctx.fillRect(floor(x),floor(y),Math.ceil(a),Math.ceil(b));
  }
  const sky=ctx.createLinearGradient(0,0,0,h);
  sky.addColorStop(0,'#092137');sky.addColorStop(.24,'#0c3a50');sky.addColorStop(.64,'#092239');sky.addColorStop(1,'#041122');
  rect(0,0,w,h,sky);
  const pool=ctx.createRadialGradient(w*.55,-h*.08,0,w*.52,h*.02,Math.max(w*.61,h*.85));
  pool.addColorStop(0,'rgba(54,181,171,.44)');pool.addColorStop(.48,'rgba(7,101,119,.14)');pool.addColorStop(1,'rgba(0,8,31,.43)');
  rect(0,0,w,h,pool);
  // Refracted shafts of different depths.
  for(let i=0;i<36;i++){
    const start=w*(.04+random()*1.13),span=1+random()*w*.055,alpha=random()*.059;
    const length=h*(.26+.64*random()),slope=-.34+(start/w-.5)*.48;
    for(let j=0;j<length;j++){
      ctx.globalAlpha=alpha*(1-j/length);
      rect(start+slope*j,j,span*(1+j/h),1,'#71f3e7');
    }
  }
  ctx.globalAlpha=1;
  for(let i=0;i<w*1.1;i++){
    const y=pow(random(),2)*h*.22;
    ctx.globalAlpha=(.03+random()*.12)*pow(1-y/(h*.22),2);
    rect(random()*w,y,2+random()*w*.065,random()*1.4,'#a8fffa');
  }
  ctx.globalAlpha=1;
  // Luminous plants with alternating blades on curved stems.
  function kelp(x,y,len,dir,base,leaf,tip){
    const offset=random()*7;
    for(let j=0;j<len;j++){
      const q=x+dir*j*.21+sin(j*.17+offset)*j*.099;
      rect(q,y-j,1,2,base);
      if(j%4===2){
        const sign=j%8===2?1:-1,branch=(1-j/len)*random()*len*.22+3;
        for(let i=0;i<branch;i++){
          const width=1+sin(i/branch*Math.PI)*branch*.28;
          rect(q+sign*(i*.72+.5),y-j-i,width,2,i>branch*.8?tip:leaf);
        }
      }
    }
  }
  function fan(x,y,angle,len,level,tint){
    const turn=(random()-.5)*1.2;
    for(let j=0;j<len;j++){
      angle+=turn/len;
      x+=sin(angle);y-=cos(angle);
      rect(x,y,level>2?2:1,2,tint);
    }
    if(level>0)for(const side of [-1,1])fan(x,y,angle*.74+side*(.32+random()*.48),len*(.57+.2*random()),level-1,tint);
    else rect(x,y,1,1,'#ffcb91');
  }
  const layers=[
    ['#0a3044','#0e4051','#10465a','#105267','#166175'],
    ['#081f35','#0c3547','#0b364a','#0a4754','#166068'],
    ['#06172b','#0a2539','#073046','#0b4854','#0d6570'],
    ['#030e1e','#081a2c','#071e33','#092f40','#10495a']
  ];
  for(let l=0;l<layers.length;l++){
    const [rock,edge,stem,leaf,tip]=layers[l];
    const ground=[];
    for(let x=0;x<w;x++){
      const side=pow(abs(2*x/w-1),2.25);
      const contour=(sin(x*.053+l*18)*.035+cos(x*.11+l)*.016+sin(x*.26)*.01+random()*.011);
      const y=floor(h*(.765+.083*l-side*(.244-.025*l)+contour));
      ground[x]=y;
      rect(x,y,1,h-y,rock);
      if(random()<.69)rect(x,y,1,random()*2,edge);
    }
    for(let i=0;i<w*.15;i++){
      const x=floor(random()*w),y=ground[x],side=abs(2*x/w-1);
      if(side<.32||random()>side+.11)continue;
      const len=Math.max(3,h*(.027+random()*.19)*side);
      if(random()<.09&&l===2)fan(x,y,random()-.5,len*.33,3,'#26747a');
      else kelp(x,y,len,x<w*.5?1:-1,stem,leaf,tip);
    }
    if(l===2){
      for(const k of [.075,.87,.946]){
        const x=floor(k*w);
        fan(x,ground[x],k>.5?-.22:.32,h*(k===.87?.063:.08),3,k===.87?'#b77975':'#518e8b');
      }
      // Distant, small bioluminescent colonies.
      for(let i=0;i<w*.065;i++){
        const x=floor(random()*w),y=ground[x];
        if(abs(2*x/w-1)<.46)continue;
        const len=3+random()*h*.063;
        for(let j=0;j<len;j++)rect(x+sin(j*.19),y-j,1,1,'#176273');
        rect(x+sin(len*.19)-1,y-len,3,2,'#45b5ac');rect(x+sin(len*.19),y-len,1,1,'#cefff5');
      }
    }
    for(let i=0;i<w*.22;i++){
      const x=floor(random()*w);
      rect(x,ground[x]+2+random()*h*.1,1+random()*4,1,edge);
    }
  }
  return img;
}
export function createSea(){
  let bg;
  const r=stream(999),dust=Array.from({length:205},()=>[r(),r(),r(),r()]);
  return (ctx,w,h,time,night)=>{
    const scale=Math.max(2,Math.round(Math.min(w,h)/245));
    const cols=Math.ceil(w/scale),rows=Math.ceil(h/scale);
    if(!bg||bg.width!==cols||bg.height!==rows)bg=environment(cols,rows);
    ctx.imageSmoothingEnabled=false;ctx.drawImage(bg,0,0,w,h);
    if(night){ctx.fillStyle='rgba(11,5,45,.39)';ctx.fillRect(0,0,w,h);}
    for(const [u,v,p,q] of dust){
      const x=Math.round(w*u+Math.sin(time*.45+q*60)*11);
      const y=Math.round((v*h-(3+4*p)*time%h+h)%h);
      const k=q>.915?2:1;
      ctx.globalAlpha=(.13+p*.61)*(.71+Math.sin(time*1.3+20*q)*.29);
      ctx.fillStyle=q>.955?'#ffdc9c':'#99e7dc';
      ctx.fillRect(x,y,k,k);
      if(q>.947){
        ctx.fillRect(x-2,y,6,2);ctx.fillRect(x,y-3,2,8);
      }
      if(q<.045){
        ctx.strokeStyle='#7fbcd2';ctx.lineWidth=1;ctx.beginPath();ctx.arc(x,y,2+3*p,0,Math.PI*2);ctx.stroke();
      }
    }
    ctx.globalAlpha=1;
  };
}
