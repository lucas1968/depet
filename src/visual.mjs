import {SPECIES} from './engine.mjs';

// Palette order: deepest shade through refracted light, then warm accents.
// Every species has its own genome, animated anatomy and a shared eye language.
const hues=[172,34,214,270,317,9,197,55,101,242,347,145];
const TAU=Math.PI*2;
const {sin,cos,abs,round,sqrt,hypot}=Math;
export function hue(a){return hues[SPECIES.indexOf(a.species)]+a.visualSeed%13-6;}
function palette(a){
  const h=hue(a);
  return [`hsl(${h+48} 58% 19%)`,`hsl(${h+39} 67% 30%)`,`hsl(${h+28} 69% 42%)`,
    `hsl(${h+14} 77% 51%)`,`hsl(${h} 82% 64%)`,`hsl(${h-6} 94% 80%)`,
    `hsl(${h-7} 96% 92%)`,'#fcfffc','#ffadac','#ffdf9b','#072637','#38638b',
    `hsl(${h+65} 97% 74%)`];
}
export function pixels(a,t=0,reaction=''){
  const s=SPECIES.indexOf(a.species),seed=a.visualSeed;
  const out=new Map(),phase=t+(seed%11)*.2,breathe=sin(phase*1.75);
  const gene=(seed%7-3)*.45;
  function noise(x,y){
    let h=(Math.imul(x+89,73856093)^Math.imul(y+59,19349663)^seed)>>>0;
    h=Math.imul(h^(h>>>16),0x45d9f3b);
    return ((h^(h>>>16))>>>0)%101;
  }
  function put(x,y,c){
    x=round(x)+48;y=round(y)+48;
    if(x>=0&&x<96&&y>=0&&y<96)out.set(y*96+x,{x,y,light:c});
  }
  function disc(x,y,r,c){
    for(let j=-r;j<=r;j++)for(let i=-r;i<=r;i++)if(hypot(j,i)<=r+.15)put(x+i,y+j,c);
  }
  function sparkle(x,y,c=7){
    for(let k=-2;k<=2;k++){put(x,y+k,c);if(abs(k)<2)put(x+k,y,c);}
  }
  function strand(x,y,dx,dy,wave,width,color,tip=0){
    const length=Math.max(abs(dx),abs(dy)),n=Math.ceil(length*1.8)+4;
    for(let j=0;j<=n;j++){
      const f=j/n,q=wave*f*sin(f*5-phase*1.6+x*.19);
      const px=x+dx*f+q*dy/length,py=y+dy*f-q*dx/length;
      const r=round(width*(1-f*.85));
      disc(px,py,r,color);
      if(r>0)put(px-r,py,color+1);
      if(j===n&&tip){disc(px,py,tip,5);put(px,py,7);}
    }
  }
  function oval(cx,cy,rx,ry,shift=0){
    for(let y=-Math.ceil(ry);y<=ry;y++)for(let x=-Math.ceil(rx);x<=rx;x++){
      const d=hypot(x/rx,y/ry);
      if(d>1)continue;
      const n=noise(x,y);
      let c=d>.92?5:d>.79?3:round(3.5-y/ry-x/rx*.6);
      if(d<.93&&n<7)c++;
      if(d<.72&&n<2)c=6;
      put(cx+x+shift*y,cy+y,Math.min(7,c));
    }
  }
  let eyeY=-1,gap=6;
  switch(s){
    case 0:{ // Medusa. The bell contracts and the filaments lag behind its rim.
      eyeY=-8;gap=8;
      for(let j=-4;j<=4;j++){
        const len=round(30-abs(j)*2.2+4*sin(j*2+seed%5)+gene+1.6*breathe);
        for(let k=0;k<=len;k++){
          const f=k/len;
          const x=j*5+sin(phase*.9-k*.16)*5*f+(2.2+f*2)*sin(j*1.35+k*.31-phase*1.9)*(.45+f);
          const y=k-2,r=j%2===0?1:round(2.3*(1-f));
          const side=j%2===0;
          for(let q=-r;q<=r;q++)put(x+q,y,side?(q===-r?3:1):(q===-r?5:q===r?2:3));
          if(k>6&&k%6===0)put(x-r,y,side?5:6);
          if(k===len){disc(x,y,side?1:2,side?4:12);put(x,y,7);}
        }
      }
      for(const sign of [-1,1]){
        for(let k=0;k<=64;k++){
          const f=k/64;
          const x=sign*(22+9*sin(f*4.4)+f*5+3*f*cos(phase*1.8+sign)),y=-5+f*32-4*sin(f*TAU+phase*.9)*f;
          put(x,y,4);if(k===64)sparkle(x,y,9);
        }
      }
      const rx=26+gene+1.25*breathe,ry=24-1.2*breathe;
      for(let y=-34;y<=6;y++)for(let x=-31;x<=31;x++){
        const u=x/rx,v=(y+4)/ry;
        const d=hypot(u,Math.min(v,0));
        const rim=1.5-3.2*u*u+1.6*cos(x*.64+sin(phase));
        if(d>1||y>rim)continue;
        const n=noise(x,y),edge=rim-y;
        let col=round(3.55-1.5*v-.65*u-.45*d+.25*cos(u*13));
        if(n<9)col++;
        if(n<2&&y<-14)col=7;
        if(d>.79)col=round(2.5+cos(u*10)*.65);
        if(d>.90)col=4;
        if(d>.955)col=6;
        if(edge<5)col=2;
        if(edge<3.7)col=4;
        if(edge<2)col=5;
        if(edge<.86)col=6;
        // Small caustics just underneath the transparent edge.
        if(v<-.43&&d>.80&&d<.91&&sin(u*21+v*4)>.26)col=5;
        if(hypot((u+.43)*2.8,(v+.7)*13)<1)col=6;
        if(abs(u)<.64&&v<-.48&&n>97)col=7;
        if(y<-17&&abs(x)<5&&abs(x)+abs(y+21)<4)col=5;
        put(x,y,col);
      }
      sparkle(-14,-19,7);sparkle(12,-17,6);
      for(let j=-2;j<=2;j++)disc(j*10,round(3-.006*j*j*100),1,6);
      break;
    }
    case 1: // Spore
      for(let i=0;i<8;i++){
        const u=i*TAU/8+phase*.18;
        strand(cos(u)*8,sin(u)*8,cos(u)*20,sin(u)*20,2,1,2,3);
        oval(cos(u)*18,sin(u)*18,6,6);
      }
      oval(0,0,17+gene,16+breathe);
      break;
    case 2: // Ray
      strand(0,6,2,30,7,2,2,1);
      for(const sign of [-1,1])for(let i=0;i<34;i++){
        const hw=16*(1-i/34),off=sin(i*.08-phase*1.8)*i*.27-2;
        for(let j=-hw;j<hw;j++)put(sign*i,j+off,j<-hw+2?6:j>hw-3?2:i%8===0?4:3);
      }
      oval(0,-1,13,11);break;
    case 3: // Orb
      for(let i=0;i<500;i++){
        const u=i/500*TAU,v=23+1.7*cos(u*6+phase);
        put(cos(u)*v,sin(u)*v,i%30<6?6:3);
        if(i%100===0)disc(cos(u+t*.5)*29,sin(u+t*.5)*29,2,5);
      }
      oval(0,0,14+breathe,14+breathe);break;
    case 4: // Moth
      for(const sign of [-1,1]){
        strand(sign*3,-7,sign*8,-19,2,1,4,1);
        const x=sign*(17+breathe*3);
        oval(x,-8,13+breathe*2,15,-sign*.31);oval(x,11,10,9,sign*.32);
        disc(x,-11,5,2);disc(x,-11,3,9);sparkle(x,12,7);
        strand(x,14,sign*2,11,2,1,4,1);
      }
      oval(0,1,9,14);gap=4;break;
    case 5: // Coral
      for(let i=-2;i<=2;i++){
        strand(i*4,4,i*8,-23+abs(i)*3,2,3,3,3);
        strand(i*6,-6,i*4+4,-18+abs(i)*2,3,2,4,2);
        strand(i*5,4,i*5,14,2,3,2,1);
      }
      oval(0,3,14,10);eyeY=3;break;
    case 6: // Wisp
      for(let j=-3;j<=3;j++)strand(j*3,0,j*2,30-abs(j)*4,7,3,3,1);
      oval(0,-3,17,17+breathe);
      for(const sign of [-1,1])strand(sign*11,-12,sign*8,-11,3,4,4,1);
      eyeY=-4;break;
    case 7: // Urchin
      for(let i=0;i<19;i++){
        const u=i*TAU/19+phase*.1,r=17+4*sin(i*5+phase);
        strand(9*cos(u),9*sin(u),r*cos(u),r*sin(u),3,2,3,1);
      }
      oval(0,0,15,15+breathe);break;
    case 8: // Larva
      for(let i=5;i>=0;i--)oval(6*i-13,5*sin(phase-i*.8),10-i,9-i*.4);
      for(const sign of [-1,1])strand(sign*4-12,-5,sign*5,-14,3,1,4,2);
      oval(-12,0,12,11);gap=5;break;
    case 9: // Diatom
      for(let i=-26;i<=26;i++)for(let j=-26;j<=26;j++){
        const r=abs(i)+abs(j);
        if(r<=26&&(r>21||i%5===0||j%5===0))put(i,j,r>24?6:r>21?4:2);
      }
      oval(0,0,13,13);break;
    case 10: // Anemone
      for(let i=0;i<10;i++){
        const u=i*TAU/10;
        for(let j=0;j<23;j++){
          const v=u+j*.035+.18*breathe,r=j+6;
          disc(cos(v)*r,sin(v)*r,round(3.3*sin(j*.15)),j<18?3:5);
        }
      }
      oval(0,0,14,14);break;
    case 11: // Comet
      for(let i=-2;i<=2;i++)strand(-4,i*4,37-abs(i)*7,i*3-10,4,3,3,1);
      oval(-10,3,15,15+breathe);eyeY=3;break;
  }
  const cx=(s===8?-12:s===11?-10:0)+round(sin(phase*.82)*(a.action==='explore'?2:1));
  const blink=cos(t*1.47+seed%13)>.993;
  const closed=reaction==='gentle'||(!reaction&&(blink||a.action==='rest'));
  for(const sign of [-1,1]){
    const x=cx+sign*gap;
    if(closed){
      for(let j=-2;j<=2;j++){
        const y=eyeY+(abs(j)===2?0:reaction==='gentle'?-1:1);
        put(x+j,y,10);put(x+j,y+1,10);
      }
    }else{
      const height=reaction==='poke'?4:3;
      for(let j=-height;j<=height;j++)for(let i=-1;i<=1;i++){
        if(abs(j)===height&&abs(i)===1)continue;
        put(x+i,eyeY+j,j===height-1?11:10);
      }
      put(x-1,eyeY-1,7);put(x,eyeY-2,7);
    }
    if(a.mood>.27)for(let j=-1;j<=1;j++){
      put(x+sign*4+j,eyeY+3,8);
      if(reaction==='gentle'||a.mood>.7)put(x+sign*4+j,eyeY+4,8);
    }
  }
  return Array.from(out.values());
}
const cache=new Map();
export function draw(ctx,a,x,y,span,phase,reaction=''){
  const stamp=Math.floor(phase*11),key=a.id;
  const code=[a.species,a.visualSeed,a.action,a.mood>.27,a.mood>.7,stamp,reaction].join('/');
  let entry=cache.get(key);
  if(!entry||entry.code!==code){
    const surface=entry?.surface??document.createElement('canvas');
    if(surface.width!==96)surface.width=surface.height=96;
    const brush=surface.getContext('2d'),colors=palette(a);
    brush.clearRect(0,0,96,96);
    for(const p of pixels(a,stamp/11,reaction)){brush.fillStyle=colors[p.light];brush.fillRect(p.x,p.y,1,1);}
    entry={surface,code};cache.set(key,entry);
  }
  ctx.imageSmoothingEnabled=false;
  const size=round(span);
  ctx.drawImage(entry.surface,round(x-size/2),round(y-size/2),size,size);
}
