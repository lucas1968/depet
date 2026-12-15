import {bundle,read,output} from './build.mjs';
import {execFileSync} from 'node:child_process';
const result=JSON.parse(execFileSync(process.execPath,['tools/evaluate.mjs'],{encoding:'utf8'}));
if(JSON.stringify(result)!==JSON.stringify(JSON.parse(read('experiments/simulation-002.json')))){
  throw Error('Recorded comparison changed. Do not reuse the 002 review for a new model.');
}
const distribution=JSON.parse(execFileSync(process.execPath,['tools/distribution.mjs'],{encoding:'utf8'}));
if(JSON.stringify(distribution)!==JSON.stringify(JSON.parse(read('experiments/distribution-002.json')))){
  throw Error('Recorded exploratory statistics changed.');
}
result.distribution=distribution;
const js=bundle('study',{
  baseline:"import {world,tick} from './genesis.mjs';\nexport const asGenesis=world;\nexport const asTick=tick;",
  genesis:read('tests/fixtures/genesis.mjs'),
  study:read('lab/study.mjs'),
  results:'export const results='+JSON.stringify(result)+';'
});
output('DEPET_Lab_002.html',read('lab/review.html').replace('/* SCRIPT */',()=>js));
