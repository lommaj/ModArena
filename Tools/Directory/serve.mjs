import { createServer } from 'node:http';
import { readFile } from 'node:fs/promises';
import { parseArgs } from 'node:util';
import { localIdentity, snapshot } from './registry.mjs';

const HOST = '127.0.0.1';

export async function serve({port=17974,source='Saved/Directory',local,clock=Date.now}) {
  const assets = new Map();
  for (const [file,type] of [['index.html','text/html'],['style.css','text/css'],['browser.mjs','text/javascript']]) {
    assets.set(file === 'index.html' ? '/' : '/' + file, {type,data:await readFile(new URL(file,import.meta.url))});
  }
  let pending;
  const server = createServer({headersTimeout:3000,requestTimeout:5000},async (req,res) => {
    function reply(status,type,body) {
      res.writeHead(status,{
        'content-type':type + '; charset=utf-8',
        'cache-control':'no-store',
        'content-security-policy':"default-src 'none'; script-src 'self'; connect-src 'self'; style-src 'self'; base-uri 'none'; frame-ancestors 'none'; form-action 'none'",
        'x-content-type-options':'nosniff','referrer-policy':'no-referrer',
      });
      res.end(body);
    }
    const authority = HOST + ':' + server.address().port;
    if (req.headers.host !== authority || (req.headers.origin && req.headers.origin !== 'http://' + authority) ||
        (req.headers['sec-fetch-site'] === 'cross-site' && req.url !== '/')) return reply(403,'text/plain','Local browser only');
    if (req.method !== 'GET') return reply(405,'text/plain','Read only');
    const asset = assets.get(req.url);
    if (asset) return reply(200,asset.type,asset.data);
    if (req.url !== '/v1/servers') return reply(404,'text/plain','Not found');
    try {
      pending ??= snapshot(source,local,clock()).finally(() => {pending = undefined;});
      reply(200,'application/json',JSON.stringify(await pending));
    } catch {reply(503,'application/json','{"status":"offline"}');}
  });
  server.maxConnections = 16;
  await new Promise((resolve,reject) => {
    server.once('error',reject);
    server.listen(port,HOST,resolve);
  });
  return {
    url:'http://' + HOST + ':' + server.address().port + '/',
    close:() => new Promise(resolve => {server.close(resolve);server.closeAllConnections();}),
  };
}

async function main() {
  const {values} = parseArgs({options:{
    source:{type:'string',default:'Saved/Directory'},port:{type:'string',default:'17974'},
    mods:{type:'string',default:'Mods'},build:{type:'string'},once:{type:'boolean'},
  }});
  const port = Number(values.port);
  if (!Number.isInteger(port) || port < 1024 || port > 65535) throw Error('port must be 1024 to 65535');
  const local = await localIdentity(values.mods,values.build);
  if (values.once) {
    console.log(JSON.stringify(await snapshot(values.source,local)));
    return;
  }
  const server = await serve({port,source:values.source,local});
  console.log('ModArena local directory ' + server.url);
  process.once('SIGINT',server.close);
  process.once('SIGTERM',server.close);
}
if (import.meta.main) main().catch(error => {console.error(error.message);process.exitCode = 1;});
