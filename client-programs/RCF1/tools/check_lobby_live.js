/* Real guest WebSockets, embedded module and AVR ROM against uzenet.us. */
const {chromium}=require('playwright');
const fs=require('fs'),path=require('path'),assert=require('assert');
const root=path.resolve(__dirname,'..'),symbols={};
for(const line of fs.readFileSync(path.join(root,'build/lobby-symbols.txt'),'utf8').split('\n')){
 const v=line.trim().split(/\s+/);if(v.length===3)symbols[v[2]]=parseInt(v[0],16)&4095;
}
const offsets=Object.fromEntries(['serial.phase','serial.pending','serial.length','stage','mask','local','op','fence','seen','phase'].map((name,i)=>[name,fs.readFileSync(path.join(root,'build/lobby-layout.bin')).readUInt16LE(i*2)]));
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio','--disable-background-timer-throttling','--disable-renderer-backgrounding','--disable-backgrounding-occluded-windows']});
 const pages=[],errors=[];
 async function enter(page){await page.keyboard.press('Enter',{delay:200});await page.waitForTimeout(150);}
 async function boot(offlineFirst=false){
  const context=await browser.newContext({viewport:{width:1000,height:900}}),page=await context.newPage();pages.push(page);
  page.on('pageerror',e=>errors.push(String(e)));
  await page.goto('https://uzenet.us/try/?rcf1-lobby=1');await page.waitForFunction(()=>Module.ready);
  await page.evaluate(({s,o})=>{window.sym=s;window.offsets=o;window.read=(n)=>Module._web_read_sram(sym[n]);window.net=(n)=>Module._web_read_sram((sym.net+offsets[n])&4095);},{s:symbols,o:offsets});
  await page.locator('#rom').setInputFiles(path.join(root,'default/RcProAm.uze'));
  await page.waitForFunction(()=>read('render_lines_count')===1,null,{timeout:120000});
  assert.equal(await page.evaluate(()=>read('first_render_line')),120);
  if(offlineFirst)await page.screenshot({path:path.join(root,'build/live-loading.png')});
  await page.waitForFunction(()=>read('rcproam_vm_ready')===1 && read('render_lines_count')===192,null,{timeout:120000});
  if(offlineFirst){
   await page.locator('canvas').focus();await page.keyboard.press('ArrowDown',{delay:150});await page.keyboard.press('Enter',{delay:200});
   await page.waitForTimeout(8000);assert.equal(await page.evaluate(()=>read('ui')),3);
   await page.keyboard.press('a',{delay:200});await page.waitForFunction(()=>read('ui')===0);
   console.log('PASS offline lobby waits through connection failures and B returns to title');
  }
  await page.locator('#guest').click();
  await page.waitForFunction(()=>document.querySelector('#networkStatus').textContent.includes('Connected'),null,{timeout:30000});
  await page.locator('canvas').focus();await page.keyboard.press('ArrowDown',{delay:150});await page.keyboard.press('Enter',{delay:200});
  return page;
 }
 try{
  const host=await boot(true);
  await host.waitForFunction(()=>read('ui')===3 && net('stage')===1,null,{timeout:30000});
  await host.waitForTimeout(7000);assert.equal(await host.evaluate(()=>read('ui')),3);
  await host.screenshot({path:path.join(root,'build/live-lobby-wait.png')});
  await enter(host);
  await host.waitForFunction(()=>read('ui')===1,null,{timeout:30000});
  assert.equal(await host.evaluate(()=>net('mask')),1);
  await enter(host);await host.waitForFunction(()=>read('ui')===2);
  await enter(host);await host.waitForFunction(()=>read('ui')===7,null,{timeout:30000});
  await enter(host);await host.waitForFunction(()=>read('ui')===5,null,{timeout:30000});
  await host.waitForFunction(()=>read('race_phase')===2,null,{timeout:45000});
  assert.equal(await host.evaluate(()=>net('phase')),2);
  const clock=()=>host.evaluate(()=>({time:performance.now(),frames:Module._main_web_frame_count(),updates:Module._web_read_sram(sym.results)+256*Module._web_read_sram((sym.results+1)&4095)}));
  const first=await clock();await host.waitForTimeout(5000);const last=await clock();
  console.log('LIVE_CADENCE',JSON.stringify({displayFps:(last.frames-first.frames)*1000/(last.time-first.time),gameFps:(last.updates-first.updates)*1000/(last.time-first.time)}));
  console.log('PASS live browser: one human starts a four-car race via profile 8');
  const late=await boot();await late.waitForTimeout(7000);
  assert.equal(await late.evaluate(()=>read('ui')),3);
  assert.equal(await late.evaluate(()=>net('stage')),0);
  assert.equal(await host.evaluate(()=>net('mask')),1);
  assert.equal(await host.evaluate(()=>net('phase')),2);
  assert.equal(await late.evaluate(()=>Module.uzenetMetrics.packetsReceived>0),true);
  await host.screenshot({path:path.join(root,'build/live-host.png')});
  await late.screenshot({path:path.join(root,'build/live-late-wait.png')});
  assert.deepEqual(errors,[]);
  console.log('PASS live browser: second human joins the active room and waits; CPU ownership stays with the host');
  await host.locator('canvas').focus();await enter(host);
  await host.waitForFunction(()=>read('ui')===8 && Module._web_read_sram(sym.ui+1)===0);
  await host.keyboard.press('ArrowDown',{delay:150});
  await host.waitForFunction(()=>Module._web_read_sram(sym.ui+1)===1);
  await host.keyboard.press('a',{delay:200});await host.waitForFunction(()=>read('ui')===5);
  await enter(host);await host.waitForFunction(()=>read('ui')===8 && Module._web_read_sram(sym.ui+1)===0);
  await host.keyboard.press('ArrowDown',{delay:150});await enter(host);
  await host.waitForFunction(()=>read('ui')===0);
  console.log('PASS live pause menu: Back default, B cancels Quit, selected Quit confirms with START');
  fs.writeFileSync(path.join(root,'build/live-lobby.json'),JSON.stringify({passed:true,players:2,soloStart:true,lateWait:true,quitConfirmed:true,hardwareTested:false}));
 }finally{
  for(const page of pages)console.log(await page.evaluate(()=>({ui:read('ui'),stage:net('stage'),mask:net('mask'),phase:net('phase'),status:document.querySelector('#networkStatus').textContent,metrics:Module.uzenetMetrics})).catch(()=>({closed:true})));
  await browser.close();
 }
})().catch(e=>{console.error(e);process.exitCode=1;});
