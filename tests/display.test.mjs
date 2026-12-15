import test from 'node:test';
import assert from 'node:assert/strict';
import {world,tick} from '../src/engine.mjs';
import {pixels} from '../src/visual.mjs';
import {fieldLayout,project} from '../src/stage.mjs';
import {pack} from '../tools/build.mjs';
const screens=[[360,740],[720,900],[1440,900]];
const populations=[42,97,7331];
test('silhouette extremes stay inside the stage at full drift and maximum touch size',()=>{
  let extent=0;
  for(const seed of populations)for(const a of world(seed,12).agents){
    for(let i=0;i<60;i++){
      const mask=pixels(a,i*.17);
      assert.ok(mask.length>180);
      for(const {x,y,light} of mask){
        extent=Math.max(extent,48-x,x+1-48,48-y,y+1-48);
        assert.ok(light>=0&&light<=12);
      }
    }
  }
  console.log('measured sprite extent in cells',extent);
  for(const [W,H] of screens)for(const sign of [-1,1])for(const boost of [0,1]){
    const room=H-(W<620?318:235);
    const {span,dx,dy}=project(W,room,sign*W,sign*H,boost);
    const half=Math.ceil(span)*extent/96+1;
    assert.ok(Math.abs(dx)+half<W/2&&Math.abs(dy)+half<room/2);
  }
});
test('twelve targets remain separated over all paired runs at the three review sizes',()=>{
  const minima=screens.map(()=>Infinity);
  for(const seed of populations){
    const w=world(seed,12);
    for(let t=0;t<1200;t++){
      for(const [index,[W,H]] of screens.entries()){
        const {points,radius}=fieldLayout(w.agents,W-(W<620?24:W*.2),H-(W<620?296:213));
        for(let i=0;i<points.length;i++)for(let j=0;j<i;j++){
          minima[index]=Math.min(minima[index],Math.hypot(points[i].x-points[j].x,points[i].y-points[j].y)/radius);
        }
      }
      tick(w);
    }
  }
  console.log('closest center spacing in radii',minima);
  assert.ok(minima.every(d=>d>=2));
});
test('rest, gentle touch and poke yield distinct visible reactions',()=>{
  for(const a of world(42,12).agents){
    const held=pixels({...a,action:'rest'},1);
    assert.notDeepEqual(held,pixels(a,1,'gentle'));
    assert.notDeepEqual(held,pixels(a,1,'poke'));
  }
});
test('single file recompiles byte-identically, has no external assets and forbids connections',()=>{
  const html=pack();
  assert.equal(html,pack());
  assert.doesNotMatch(html,/<script[^>]+src=|rel="stylesheet"|https?:\/\/|@import|\b(fetch|XMLHttpRequest|WebSocket|sendBeacon)\b/);
  assert.match(html,/connect-src 'none'/);
});
