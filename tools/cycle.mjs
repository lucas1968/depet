// A bounded run. Retain failed output, never merge, deploy, contact peers or edit thresholds.
import {spawnSync} from 'node:child_process';
import {mkdirSync,mkdtempSync,readFileSync,writeFileSync,readdirSync,existsSync} from 'node:fs';
import {createHash} from 'node:crypto';
import {isDeepStrictEqual} from 'node:util';
const options={encoding:'utf8',timeout:60000,maxBuffer:4*1024*1024};
const started=Date.now();
const hash=file=>createHash('sha256').update(readFileSync(file)).digest('hex');
const files=dir=>readdirSync(dir).filter(n=>n.endsWith('.test.mjs')).sort().map(n=>dir+'/'+n);
const git=(...args)=>spawnSync('git',args,options).stdout?.trim()||null;
const inRepo=existsSync('.git');
const ref=inRepo?git('rev-parse','HEAD'):null;
const branch=inRepo?git('branch','--show-current'):null;
mkdirSync('.local/runs',{recursive:true});
const folder=mkdtempSync('.local/runs/'+new Date().toISOString().replace(/[:.]/g,'-')+'-');
const save=(name,data)=>writeFileSync(folder+'/'+name,data,{flag:'wx'});
const receipt={started:new Date(started).toISOString(),ref,branch,node:process.version,folder,
  dirty:inRepo?!!git('status','--porcelain'):null,steps:[],status:'HOLD',browser:'Run /check on this build',human:'Unrated'};
function run(name,...args){
  const budget=120000-(Date.now()-started);
  if(budget<=0)throw Error('Two-minute cycle budget exhausted');
  const r=spawnSync(process.execPath,args,{...options,timeout:Math.min(options.timeout,budget)});
  save(name,r.stdout??'');
  if(r.stderr)save(name+'.stderr',r.stderr);
  receipt.steps.push({file:name,exit:r.status,signal:r.signal});
  if(r.status!==0)throw Error('Stopped at '+name+' '+(r.error?.message??''));
  return r.stdout;
}
try{
  const frozen={'tools/evaluate.mjs':'a53ca07a7e5f52f3ec29d1bb1ea18001bd28267c9a3f5f43a09b6fa6ec0fac84',
    'experiments/simulation-002.json':'64ffd0e3fec7bb78813c01986d06edcf4e47b9ade7343395fa82837a0e1baaba'};
  for(const [file,expected] of Object.entries(frozen))if(hash(file)!==expected)throw Error('Frozen input changed '+file);
  receipt.inputs=Object.fromEntries(['CONSTITUTION.md','docs/EXPERIMENT-002.md','docs/ROADMAP.md',
    ...files('tests'),...Object.keys(frozen),'src/engine.mjs'].map(f=>[f,hash(f)]));
  run('tests.tap','--test','--test-reporter=tap',...files('tests'));
  const data=JSON.parse(run('simulation.json','tools/evaluate.mjs'));
  run('distribution.json','tools/distribution.mjs');
  const baseline=JSON.parse(readFileSync('experiments/simulation-002.json','utf8'));
  const referenceMatch=isDeepStrictEqual(data,baseline);
  receipt.matches002=referenceMatch;
  receipt.vs002={switchesPerMinute:data.after.perMinute-baseline.after.perMinute,
    repeatPairs:data.after.repeated-baseline.after.repeated,encounters:data.after.encounters-baseline.after.encounters};
  run('build.txt','tools/build.mjs');
  run('browser-fixture.txt','tools/browser-check.mjs');
  if(referenceMatch)run('review.txt','tools/review.mjs');
  receipt.apps=['DEPET_v0.1.html','browser-check.html',...(referenceMatch?['DEPET_Lab_002.html']:[])].map(name=>{
    const file='dist/'+name;
    save(name,readFileSync(file));return {name,sha256:hash(file)};
  });
  if(branch==='experiment/003-social-diversity'||existsSync('docs/EXPERIMENT-003.md')){
    const plan='docs/EXPERIMENT-003.md';
    if(!existsSync(plan)||hash(plan)!==hash('lab/plan-003.md'))throw Error('Missing or changed 003 plan');
    const c=data.after,b=baseline.after;
    receipt.gates003={changed:data.candidate!==baseline.candidate,repeatPairs:c.repeated>=b.repeated+4,
      contactFloor:c.encounters>=b.encounters*.9,
      activity:data.rows.every((r,i)=>r.after.activePct>=baseline.rows[i].after.activePct-5)};
    if(!Object.values(receipt.gates003).every(Boolean))throw Error('Experiment 003 target missed');
  }
  receipt.status='TECHNICAL_PASS_REVIEW_REQUIRED';
  receipt.next=referenceMatch?'Review masked motion and isolate familiarity bias in 003.':'Review candidate against 002 before preserving a new baseline.';
}catch(e){
  receipt.reason=e.message;process.exitCode=1;
}finally{
  receipt.elapsedMs=Date.now()-started;
  save('receipt.json',JSON.stringify(receipt,null,2)+'\n');
  console.log(receipt.status,folder,receipt.reason??'');
}
