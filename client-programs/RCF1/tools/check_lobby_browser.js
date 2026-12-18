/* Smoke-test the packaged WebAssembly emulator with the actual AVR ROM. */
const {chromium}=require('playwright');
const fs=require('fs'),path=require('path'),http=require('http'),assert=require('assert');
const root=path.resolve(__dirname,'..'),web=path.join(root,'build/web');
const symbols={};
for(const line of fs.readFileSync(path.join(root,'build/lobby-symbols.txt'),'utf8').split('\n')){
 const v=line.trim().split(/\s+/);if(v.length===3)symbols[v[2]]=parseInt(v[0],16)&4095;
}
(async()=>{
 const server=http.createServer((req,res)=>{
  if(req.url.startsWith('/api/')){res.setHeader('Content-Type','application/json');res.end(req.url.startsWith('/api/roms')?'{"roms":[]}':'{"browser_guests":false}');return;}
  const p=path.resolve(web,'.'+req.url.split('?')[0]);
  if(!p.startsWith(web+path.sep)){res.writeHead(403).end();return;}
  fs.readFile(p,(e,b)=>{res.writeHead(e?404:200,{'Content-Type':({'.js':'text/javascript','.html':'text/html','.wasm':'application/wasm'})[path.extname(p)]||'application/octet-stream'});res.end(e?'Missing':b);});
 });
 await new Promise(r=>server.listen(18864,'127.0.0.1',r));
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio','--disable-background-timer-throttling']});
 const page=await browser.newPage({viewport:{width:1000,height:900}});const errors=[];
 page.on('pageerror',e=>errors.push(String(e)));
 try{
  await page.goto('http://127.0.0.1:18864/index.html');await page.waitForFunction(()=>Module.ready);
  await page.evaluate(s=>{window.sym=s;window.read=(n)=>Module._web_read_sram(sym[n]);},symbols);
  await page.locator('#rom').setInputFiles(path.join(root,'default/RcProAm.uze'));
  await page.waitForFunction(()=>read('rcproam_vm_ready')===1 && read('render_lines_count')===192,null,{timeout:120000});
  assert.equal(await page.evaluate(()=>read('ui')),0);
  await page.screenshot({path:path.join(root,'build/browser-title.png')});
  await page.locator('canvas').focus();await page.keyboard.press('Enter',{delay:200});
  await page.waitForFunction(()=>read('ui')===1);
  await page.keyboard.press('Enter',{delay:200});await page.waitForFunction(()=>read('ui')===2);
  await page.keyboard.press('Enter',{delay:200});await page.waitForFunction(()=>read('ui')===7);
  await page.keyboard.press('Enter',{delay:200});await page.waitForFunction(()=>read('ui')===5,null,{timeout:30000});
  await page.waitForFunction(()=>read('race_phase')===2,null,{timeout:30000});
  await page.keyboard.down('s');await page.waitForTimeout(3000);await page.keyboard.up('s');
  await page.screenshot({path:path.join(root,'build/browser-race.png')});
  assert.equal(await page.evaluate(()=>read('rcp_late_prepares')),0);
  assert.deepEqual(errors,[]);console.log('PASS packaged browser: SD boot, title, local setup, track preview, upgrades, flyby/countdown and racing');
 }finally{await browser.close();server.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
