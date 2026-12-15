import {SPECIES} from './engine.mjs';
// A discrete 33×33 luminous organism mask, not pre-rendered artwork.
export function pixels(a,phase=0){
 const s=SPECIES.indexOf(a.species), seed=a.visualSeed, out=[]; const wobble=Math.sin(phase)*.8;
 for(let y=-16;y<=16;y++)for(let x=-16;x<=16;x++){
   const xx=x+wobble*Math.sin(y*.3), r=Math.hypot(xx,y), t=Math.atan2(y,xx);let inside=false;
   switch(s){
   case 0:inside=(y<3&&Math.hypot(xx,y*1.5)<11)||(y>=1&&y<14&&Math.abs(Math.sin(xx*.88+Math.sin(y*.6)))<.25&&Math.abs(xx)<9);break;
   case 1:inside=r<8+3*Math.sin(t*5+seed%9)||Math.abs(r-13)<.8&&Math.sin(t*7)> .8;break;
   case 2:inside=Math.abs(y)<(13-Math.abs(xx))*.45+Math.sin(xx*.6)*2&&Math.abs(xx)<14||Math.abs(xx)<1&&y>0&&y<15;break;
   case 3:inside=r<10&&r>6||r<3;break;
   case 4:inside=Math.hypot(Math.abs(xx)-7,y*1.25)<7&&Math.abs(xx)>2||Math.abs(xx)<2&&Math.abs(y)<10;break;
   case 5:inside=y>1&&Math.abs(xx)<5||y<8&&Math.abs(xx)<12&&Math.abs(Math.sin(xx*.5+y*.29))<.32&&y>-13;break;
   case 6:inside=Math.hypot(xx*.8,y)<9||y>0&&y<15&&Math.abs(xx-4*Math.sin(y*.5+phase))<2;break;
   case 7:inside=r<6||r<14&&Math.abs(Math.sin(t*9))<.17;break;
   case 8:inside=Math.abs(y-4*Math.sin(xx*.3+phase))<3.6&&Math.abs(xx)<13;break;
   case 9:inside=Math.abs(xx)+Math.abs(y)<13&&(Math.abs(xx)+Math.abs(y)>10||Math.abs(Math.sin(y*1.5))<.3);break;
   case 10:inside=r<5||r<14&&Math.sin(t*6+r*.4)> .65;break;
   case 11:inside=Math.hypot(xx+5,y)<6||xx>0&&xx<15&&Math.abs(y+Math.sin(xx*.5+phase)*2)<(15-xx)*.29;break;
   }
   if(inside){const n=((Math.imul(x+17,73856093)^Math.imul(y+17,19349663)^seed)>>>0)%100;out.push({x:x+16,y:y+16,light:n<17?2:n<45?1:0});}
 } return out;
}
export function draw(ctx,a,x,y,scale,phase){
 const hue=(a.visualSeed%360+SPECIES.indexOf(a.species)*19)%360, palette=[`hsl(${hue} 58% 37%)`,`hsl(${hue} 77% 63%)`,`hsl(${hue+24} 90% 86%)`];
 ctx.save();ctx.translate(Math.round(x-16*scale),Math.round(y-16*scale));
 for(const p of pixels(a,phase)){ctx.fillStyle=palette[p.light];ctx.fillRect(p.x*scale,p.y*scale,scale,scale);}ctx.restore();
}
