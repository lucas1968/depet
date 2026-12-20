// Prepare one isolated worktree only when explicitly invoked.
import {execFileSync} from 'node:child_process';
import {existsSync,copyFileSync,constants} from 'node:fs';
import {resolve} from 'node:path';
const call=(dir,...args)=>execFileSync('git',args,{cwd:dir,encoding:'utf8',timeout:15000}).trim();
const here=process.cwd(),target=resolve(here,'../DEPET-E003');
if(!existsSync('.git'))throw Error('Run this inside a Git clone of the experiment/002-recognition branch');
if(existsSync(target)||existsSync('docs/EXPERIMENT-003.md'))throw Error('Refusing to replace an existing experiment');
if(call(here,'status','--porcelain'))throw Error('Preserve current edits before branching');
if(call(here,'branch','--show-current')!=='experiment/002-recognition')throw Error('Start at the reviewed 002 branch');
const branch='experiment/003-social-diversity';
call(here,'worktree','add','-b',branch,target,'HEAD');
copyFileSync('lab/plan-003.md',target+'/docs/EXPERIMENT-003.md',constants.COPYFILE_EXCL);
call(target,'add','docs/EXPERIMENT-003.md');
call(target,'-c','user.name=DEPET Lab','-c','user.email=depet-lab@localhost','commit','-m','Preregister experiment 003 before changing any behavior');
console.log(branch,target);
console.log('Read docs/EXPERIMENT-003.md in that worktree. Run npm run cycle on the isolated candidate.');
