import {readFileSync,writeFileSync,mkdirSync} from 'node:fs';
import {resolve} from 'node:path';
import {Script} from 'node:vm';
import {createHash} from 'node:crypto';
import {fileURLToPath} from 'node:url';
const root=fileURLToPath(new URL('../',import.meta.url));
export const read=file=>readFileSync(resolve(root,file),'utf8');
// Small, deliberately limited packer for our local named imports. Unknown syntax fails compilation.
export function bundle(entry,files){
  const done=new Set(),parts=["'use strict';const modules=Object.create(null);"];
  function visit(name){
    if(done.has(name))return;
    done.add(name);
    const exports=[];
    const source=(files?.[name]??read('src/'+name+'.mjs'))
      .replace(/^import\s*\{([^}]+)\}\s*from\s*['"]\.\/([\w-]+)\.mjs['"];?/gm,(_,imports,id)=>{
        visit(id);
        return 'const {'+imports+'}=modules["'+id+'"];';
      })
      .replace(/^export (const|function) (\w+)/gm,(_,type,id)=>{exports.push(id);return type+' '+id;});
    parts.push('modules["'+name+'"]=(()=>{\n'+source+'\nreturn {'+exports.join(',')+'};})();');
  }
  visit(entry);
  const js='(()=>{\n'+parts.join('\n')+'\n})();';
  new Script(js);return js;
}
export function output(name,html){
  mkdirSync(resolve(root,'dist'),{recursive:true});
  writeFileSync(resolve(root,'dist',name),html);
  console.log(name,Buffer.byteLength(html),'bytes',createHash('sha256').update(html).digest('hex'));
}
export function pack(){
  const js=bundle('app');
  return read('index.html').replace('<link rel="stylesheet" href="style.css">',()=>'<style>'+read('style.css')+'</style>')
    .replace('<script type="module" src="src/app.mjs"></script>',()=>'<script>'+js+'</script>');
}
if(process.argv[1]===fileURLToPath(import.meta.url))output('DEPET_v0.1.html',pack());
