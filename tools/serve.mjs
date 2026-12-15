import {createServer} from 'node:http';
import {readFileSync} from 'node:fs';
const files=new Map([
  ['/','DEPET_v0.1.html'],['/lab','DEPET_Lab_002.html'],['/check','browser-check.html']
]);
const port=Number(process.argv[2]||8000);
createServer((req,res)=>{
  const file=files.get(req.url);
  if(!file){res.writeHead(404);return res.end('Not found');}
  try{
    const page=readFileSync(new URL('../dist/'+file,import.meta.url));
    res.writeHead(200,{'Content-Type':'text/html; charset=utf-8','Cache-Control':'no-store'});
    res.end(page);
  }catch{res.writeHead(503);res.end('Run npm run build first.');}
}).listen(port,'127.0.0.1',()=>console.log('http://127.0.0.1:'+port+'   /   /lab   /check'));
