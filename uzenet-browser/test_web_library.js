const assert=require('node:assert/strict'),fs=require('node:fs'),http=require('node:http'),path=require('node:path'),crypto=require('node:crypto');
const {chromium,firefox}=require('playwright');
(async()=>{
 const root=path.resolve(__dirname,'../uzenet-site/try');
 const rom=Buffer.from(':02000000FFCF30\n:00000001FF\n');
 const hash=crypto.createHash('sha256').update(rom).digest('hex');
 const games=[1,2].map(id=>({id,title:'Game '+id,file_name:'game'+id+'.hex',build:1,file_size:rom.length,sha256:hash}));
 let corrupt=false,browser;
 const server=http.createServer((req,res)=>{
  res.setHeader('Content-Type','application/json');
  if(req.url==='/api/config'){res.end(JSON.stringify({browser_guests:true}));return;}
  if(req.url==='/api/roms'){res.end(JSON.stringify({roms:games}));return;}
  if(/^\/api\/roms\/\d\/download$/.test(req.url)){res.end(corrupt?Buffer.alloc(rom.length):rom);return;}
  const file=path.resolve(root,'.'+decodeURIComponent(req.url.split('?')[0]));
  if(!file.startsWith(root+path.sep)){res.writeHead(403).end();return;}
  fs.readFile(file,(e,data)=>{if(e){res.writeHead(404).end();return;}res.setHeader('Content-Type',file.endsWith('.wasm')?'application/wasm':file.endsWith('.js')?'text/javascript':'text/html');res.end(data);});
 });await new Promise(r=>server.listen(0,'127.0.0.1',r));
 try{
  browser=await (process.env.WEB_BROWSER==='firefox'?firefox:chromium).launch({headless:true,...(process.env.WEB_BROWSER==='firefox'?{}:{channel:'msedge'})});
  const page=await browser.newPage({viewport:{width:1100,height:1000}});
  await page.goto(`http://127.0.0.1:${server.address().port}/index.html`);
  await page.waitForFunction(()=>Module.ready && document.getElementById('gameLibrary').options.length===2);
  await page.locator('#gameLibrary').selectOption('2');await page.locator('#loadGame').click();
  await page.waitForFunction(()=>document.getElementById('status').textContent.startsWith('Loaded Game 2'));
  assert.match(await page.evaluate(()=>Module.ccall('mainui_get_current_rom_name','string',[],[])),/game2/);
  corrupt=true;await page.locator('#gameLibrary').selectOption('1');await page.locator('#loadGame').click();
  await page.waitForFunction(()=>document.getElementById('status').textContent.includes('verification failed'));
  assert.match(await page.evaluate(()=>Module.ccall('mainui_get_current_rom_name','string',[],[])),/game2/,'failed downloads do not replace the running ROM');
  await page.locator('#rom').setInputFiles({name:'own.hex',mimeType:'text/plain',buffer:rom});
  await page.waitForFunction(()=>document.getElementById('status').textContent==='Loaded own.hex');
  assert.match(await page.evaluate(()=>Module.ccall('mainui_get_current_rom_name','string',[],[])),/own/);
  console.log('PASS: multi-game catalog, selected download, hash rejection and own-ROM upload');
 }finally{if(browser)await browser.close();await new Promise(r=>server.close(r));}
})().catch(e=>{console.error(e);process.exitCode=1;});
