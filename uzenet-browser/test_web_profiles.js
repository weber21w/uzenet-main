const {chromium}=require('playwright'),fs=require('fs'),http=require('http'),path=require('path'),assert=require('assert');
const root=path.resolve(__dirname,'../uzenet-site'),out=path.resolve(__dirname,'../build/radio-profile');
fs.mkdirSync(out,{recursive:true});
(async()=>{
 const server=http.createServer((req,res)=>{
  if(req.url.startsWith('/api/')){res.setHeader('Content-Type','application/json');res.end('{"roms":[],"browser_guests":false}');return;}
  let file=path.resolve(root,'.'+req.url.split('?')[0]);if(file===path.join(root,'try'))file=path.join(file,'index.html');
  if(!file.startsWith(root+path.sep)){res.writeHead(403).end();return;}
  fs.readFile(file,(e,b)=>{res.writeHead(e?404:200,{'Content-Type':({'.js':'text/javascript','.html':'text/html','.wasm':'application/wasm'})[path.extname(file)]||'application/octet-stream'});res.end(e?'Missing':b);});
 });
 await new Promise(r=>server.listen(18842,r));
 const browser=await chromium.launch({channel:'msedge',headless:true});
 const page=await browser.newPage({viewport:{width:1100,height:950}});
 try{
  await page.goto('http://localhost:18842/try/');await page.waitForFunction(()=>Module.ready);
  await page.locator('#rom').setInputFiles(path.resolve(__dirname,'../client-programs/UzenetRadio/default/UN_RADIO.UZE'));
  await page.waitForFunction(()=>document.querySelector('#status').textContent==='Loaded UN_RADIO.UZE');
  const config=()=>page.evaluate(()=>{Module._main_web_save();return {radio:Module.FS.readFile('/user/radio.cfg',{encoding:'utf8'}),normal:Module.FS.readFile('/user/config.cfg',{encoding:'utf8'})};});
  let c=await config();assert.match(c.radio,/RenderPath=2\b/);assert.match(c.normal,/RenderPath=3\b/);
  await page.waitForTimeout(4000);await page.screenshot({path:path.join(out,'classic-2x.png')});
  const frog=Array.from(fs.readFileSync('C:/uzebox-master/demos/FrogFeast/default/FRGFEAST.uze'));
  await page.evaluate(b=>{Module.FS.writeFile('/user/roms/FROG.UZE',new Uint8Array(b));if(!Module.ccall('mainui_load_rom_file','number',['string'],['/user/roms/FROG.UZE']))throw Error('Frog load failed');},frog);
  c=await config();assert.match(c.normal,/RenderPath=3\b/);assert.match(c.radio,/RenderPath=2\b/);
  await page.evaluate(()=>{const f='/user/radio.cfg';Module.FS.writeFile(f,Module.FS.readFile(f,{encoding:'utf8'}).replace('RenderPath=2','RenderPath=1'));Module.ccall('mainui_load_rom_file','number',['string'],['/user/roms/UN_RADIO.UZE']);});
  c=await config();assert.match(c.radio,/RenderPath=1\b/);assert.match(c.normal,/RenderPath=3\b/);
  assert.equal(await page.evaluate(()=>Module.ccall('mainui_load_rom_file','number',['string'],['/user/roms/missing.uze'])),0);
  c=await config();assert.match(c.radio,/RenderPath=1\b/);assert.match(c.normal,/RenderPath=3\b/);
  await page.evaluate(()=>Module.flushStorage());await page.reload();await page.waitForFunction(()=>Module.ready);
  await page.evaluate(()=>{if(!Module.ccall('mainui_load_rom_file','number',['string'],['/user/roms/UN_RADIO.UZE']))throw Error('Reload failed');});
  c=await config();assert.match(c.radio,/RenderPath=1\b/);assert.match(c.normal,/RenderPath=3\b/);
  console.log('PASS: Radio defaults to Classic 2X; normal config restored; Radio preference survives switching, failed loads, and page reload.');
 }finally{await browser.close();server.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
