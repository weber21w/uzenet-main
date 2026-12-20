/* Real guest WebSockets, embedded module and AVR ROM against uzenet.us. */
const {chromium}=require('playwright');
const fs=require('fs'),path=require('path'),assert=require('assert');
const root=path.resolve(__dirname,'..'),symbols={};
for(const line of fs.readFileSync(process.env.RCP_SYMBOLS || path.join(root,'build/lobby-symbols.txt'),'utf8').split('\n')){
 const v=line.trim().split(/\s+/);if(v.length===3)symbols[v[2]]=parseInt(v[0],16)&4095;
}
const layoutFields=['serial.phase','serial.pending','serial.length','stage','mask','local','op','fence','seen','phase'];
if(process.env.RCP_RECOVERY_CHECK)layoutFields.push('host','countdown');
const offsets=Object.fromEntries(layoutFields.map((name,i)=>[name,fs.readFileSync(process.env.RCP_LAYOUT || path.join(root,'build/lobby-layout.bin')).readUInt16LE(i*2)]));
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio','--disable-background-timer-throttling','--disable-renderer-backgrounding','--disable-backgrounding-occluded-windows']});
 const pages=[],errors=[];
 const localRoom=process.env.RCP_NATIVE_ROOM_COMMAND?new (require('./browser_native_room').BrowserNativeRoom)(pages,JSON.parse(process.env.RCP_NATIVE_ROOM_COMMAND)):
  process.env.RCP_LOCAL_RELAY?new (require('./browser_local_room').BrowserLocalRoom)(pages):null;
 if(localRoom)localRoom.start();
 async function enter(page){await page.keyboard.press('Enter',{delay:200});await page.waitForTimeout(150);}
 async function boot(offlineFirst=false){
  const context=await browser.newContext({viewport:{width:1000,height:900}}),page=await context.newPage();pages.push(page);
  const player=pages.length-1;
  if(localRoom)await context.exposeBinding('__localRcf1Packet',(_source,kind,p)=>localRoom.receive(player,kind,p));
  if(process.env.RCP_WEB_CANDIDATE)await context.route(/\/try\/cuzebox[^/]*\.(js|wasm)(?:\?.*)?$/,route=>{
   const wasm=new URL(route.request().url()).pathname.endsWith('.wasm');
   if(localRoom && !wasm){
    const body=fs.readFileSync(path.join(process.env.RCP_WEB_CANDIDATE,'cuzebox.js'),'utf8').replace('function updateMemoryViews(){','Module.__cadenceHeap=()=>HEAPU8;function updateMemoryViews(){');
    return route.fulfill({body,contentType:'text/javascript'});
   }
   return route.fulfill({path:path.join(process.env.RCP_WEB_CANDIDATE,wasm?'cuzebox.wasm':'cuzebox.js'),contentType:wasm?'application/wasm':'text/javascript'});
  });
  page.on('pageerror',e=>errors.push(String(e)));
  await page.goto('https://uzenet.us/try/?rcf1-lobby=1');await page.waitForFunction(()=>Module.ready);
  await page.evaluate(({s,o,txSize})=>{window.sym=s;window.offsets=o;window.uartTxMask=txSize-1;window.read=(n)=>Module._web_read_sram(sym[n]);window.net=(n)=>Module._web_read_sram((sym.net+offsets[n])&4095);},{s:symbols,o:offsets,txSize:Number(process.env.RCP_TX_SIZE || 32)});
  if(localRoom)await page.evaluate(()=>{
   Module.uzenetPlayerName='LOCAL TEST';
   Module.uzenetPacket=(kind,p)=>window.__localRcf1Packet(kind,Array.from(p));
   Module.uzenetReset=()=>setTimeout(()=>Module._web_uart_connect(1),0);
  });
  if(process.env.RCP_STREAM_CHECK)await page.evaluate(()=>{
   window.streamPackets=[];const send=Module.uzenetPacket;
   window.cadenceTrace=[];
   window.recoveryCountdowns=[];
   window.recoveryOwnership=[];
   function observe(){
    if(read('ui')===4 && net('stage')===4 && window.raceWasActive && !window.firstLinkFailure)window.firstLinkFailure={at:performance.now(),frame:Module._main_web_frame_count(),moduleState:Module._web_net_state?.(),uartDebug:Module._web_net_uart_debug?.(),commands:commandFrames.slice(),net:Object.fromEntries(Object.keys(offsets).map(k=>[k,net(k)])),raw:Array.from({length:110},(_,i)=>Module._web_read_sram(sym.net+i)),uartFrames:uartFrames.slice()};
    if(read('ui')===5){
     window.raceWasActive=true;
     if(offsets.countdown!==undefined && recoveryCountdowns.at(-1)!==net('countdown')){
      recoveryCountdowns.push(net('countdown'));
      recoveryOwnership.push({countdown:net('countdown'),owned:net('mask')&net('local')});
     }
     const rb=Module._web_read_sram;
     cadenceTrace.push({at:performance.now(),frame:Module._main_web_frame_count(),op:net('op'),pending:net('serial.pending'),length:net('serial.length'),rxCount:rb(sym.net+26),tag:rb(sym.net+38),rx:(rb(sym.uart_rx_head)-rb(sym.uart_rx_tail)+32)&31,tx:(rb(sym.uart_tx_head)-rb(sym.uart_tx_tail)+uartTxMask+1)&uartTxMask});
     if(cadenceTrace.length>1500)cadenceTrace.shift();
    }requestAnimationFrame(observe);
   }requestAnimationFrame(observe);
   window.uartFrames=[];window.commandFrames=[];
   for(const name of ['uzenetByte','uzenetReply']){
    const original=Module[name];let frame=[],escaped=false;
    Module[name]=function(value){
     if(value===126){
      if(frame.length){
       uartFrames.push({name,frame});if(uartFrames.length>24)uartFrames.shift();
       if(frame[0]===0x30 || frame[0]===0xb1){commandFrames.push({name,frame,at:performance.now()});if(commandFrames.length>64)commandFrames.shift();}
      }
      frame=[];escaped=false;
     }else if(escaped){frame.push(value^32);escaped=false;}
     else if(value===125)escaped=true;else frame.push(value);
     return original.apply(this,arguments);
    };
   }
   Module.uzenetPacket=function(kind,p){
    if(p.length===72 && (p[29]===2 || p[29]===3))streamPackets.push({at:performance.now(),records:p[25]/11,car:p[32]&3,frame:Module._main_web_frame_count()});
    return send.apply(this,arguments);
   };
  });
  await page.locator('#rom').setInputFiles(process.env.RCP_TEST_ROM || path.join(root,'default/RcProAm.uze'));
  await page.waitForFunction(()=>read('render_lines_count')===1,null,{timeout:120000});
  assert.equal(await page.evaluate(()=>read('first_render_line')),120);
  if(offlineFirst)await page.screenshot({path:path.join(root,'build/live-loading.png')});
  await page.waitForFunction(()=>read('rcproam_vm_ready')===1 && read('render_lines_count')===192,null,{timeout:120000});
  if(process.env.RCP_OFFLINE_CADENCE)return page;
  if(offlineFirst){
   await page.locator('canvas').focus();await page.keyboard.press('ArrowDown',{delay:150});await page.keyboard.press('Enter',{delay:200});
   await page.waitForTimeout(8000);assert.equal(await page.evaluate(()=>read('ui')),3);
   await page.keyboard.press('a',{delay:200});await page.waitForFunction(()=>read('ui')===0);
   console.log('PASS offline lobby waits through connection failures and B returns to title');
  }
  if(localRoom)await page.evaluate(()=>Module._web_uart_connect(1));
  else{
   await page.locator('#guest').click();
   await page.waitForFunction(()=>document.querySelector('#networkStatus').textContent.includes('Connected'),null,{timeout:30000});
  }
  await page.locator('canvas').focus();await page.keyboard.press('ArrowDown',{delay:150});await page.keyboard.press('Enter',{delay:200});
  return page;
 }
 try{
  if(process.env.RCP_OFFLINE_CADENCE){
   const sample=async(label,targets)=>{
    const results=await Promise.all(targets.map(p=>p.evaluate(()=>new Promise(resolve=>{
     const start=performance.now(),first=Module._main_web_frame_count();let raf=0,previous=start,maxGap=0;
     const vsync=()=>read('vsync_counter')+256*Module._web_read_sram(sym.vsync_counter+1);
     const v=vsync();
     function tick(){const now=performance.now();maxGap=Math.max(maxGap,now-previous);previous=now;raf++;
      if(now-start>=10000)resolve({seconds:(now-start)/1000,frames:Module._main_web_frame_count()-first,vsync:(vsync()-v+65536)%65536,raf,maxGap});
      else requestAnimationFrame(tick);
     }requestAnimationFrame(tick);
    }))));console.log(label,JSON.stringify(results));return results;
   };
   const one=await boot(false);await sample('SINGLE_TITLE',[one]);
   const two=await boot(false);await sample('TWO_TITLES',[one,two]);await two.close();pages.pop();
   await one.locator('canvas').focus();await enter(one);await one.waitForFunction(()=>read('ui')===1);
   await enter(one);await one.waitForFunction(()=>read('ui')===2);await enter(one);await one.waitForFunction(()=>read('ui')===7);
   await one.keyboard.press('s',{delay:200});await enter(one);await one.waitForFunction(()=>read('ui')===5);
   await one.keyboard.down('a');await one.waitForTimeout(5000);
   const racing=await sample('SINGLE_OFFLINE_RACE',[one]);
   fs.writeFileSync(path.join(root,'build/offline-browser-cadence.json'),JSON.stringify({racing},null,2));return;
  }
  const one=await boot(false),two=await boot(false);
  const state=p=>p.evaluate(()=>({ui:read('ui'),cursor:Module._web_read_sram(sym.ui+1),track:Module._web_read_sram(sym.ui+5),net:Object.fromEntries(Object.keys(offsets).map(k=>[k,net(k)])),series:Array.from({length:14},(_,i)=>Module._web_read_sram(sym.rcp_series+i)),status:document.querySelector('#networkStatus').textContent,metrics:Module.uzenetMetrics}));
  console.log('CONNECTED',JSON.stringify(await Promise.all([state(one),state(two)])));
  await one.waitForFunction(()=>net('mask')===3 && net('stage')===1,null,{timeout:45000});
  await two.waitForFunction(()=>net('mask')===3 && net('stage')===1,null,{timeout:45000});
  const host=(await one.evaluate(()=>net('local')))===1?one:two,guest=host===one?two:one;
  await host.locator('canvas').focus();await enter(host);await host.waitForFunction(()=>read('ui')===1);
  for(let n=0;n<3;n++){
   await host.keyboard.press('ArrowDown',{delay:120});await host.waitForTimeout(80);
   await host.waitForFunction(expected=>Module._web_read_sram(sym.ui+1)===expected,n+1);
  }
  await host.keyboard.press('ArrowRight',{delay:120});
  assert.equal((await state(host)).track&64,64);
  await enter(host);await host.waitForFunction(()=>read('ui')===2);await enter(host);
  try{
   await Promise.all([host,guest].map(p=>p.waitForFunction(()=>read('ui')===7,null,{timeout:45000})));
  }finally{console.log('SETUP',JSON.stringify(await Promise.all([state(host),state(guest)])));}
  assert.equal((await state(guest)).track&64,64);
  // A CONFIG can arrive inside a WAIT-screen draw. Check the visible atlas,
  // not just ui.screen, so a stale waiting image cannot pass this test.
  const art=Number(fs.readFileSync(path.join(root,'assets/menu_assets.h'),'utf8').match(/RCP_MENU_ART_SPI (\d+)/)[1]);
  const expectedAtlas=Array.from(fs.readFileSync(path.join(root,'assets/results_bank.bin')).subarray(art-0x8000+3*2048,art-0x8000+4*2048));
  for(const p of [host,guest])await p.waitForFunction(expected=>read('rcproam_vm_ready')===1 && expected.every((v,i)=>Module._web_read_sram((sym.rcproam_vm_ram_tiles+i)&4095)===v),expectedAtlas,{timeout:15000});
  if(process.env.RCP_STREAM_CHECK){
   const monitor=p=>p.evaluate(expected=>new Promise(resolve=>{
    let fields=0,blank=0,atlasChanges=0;
    function sample(){
     blank+=read('rcproam_vm_ready')!==1;
     if(fields%8===0)atlasChanges+=!expected.every((v,i)=>Module._web_read_sram((sym.rcproam_vm_ram_tiles+i)&4095)===v);
     if(++fields===180)resolve({fields,blank,atlasChanges});else requestAnimationFrame(sample);
    }requestAnimationFrame(sample);
   }),expectedAtlas);
   const checks=Promise.all([monitor(host),monitor(guest)]);
   for(const p of [host,guest]){
    await p.keyboard.press('ArrowDown',{delay:120});await p.waitForTimeout(100);
    await p.keyboard.press('ArrowUp',{delay:120});
   }
   const menu=await checks;assert(menu.every(v=>!v.blank && !v.atlasChanges));
   console.log('PASS connected cursor movements retain atlas and display',JSON.stringify(menu));
  }
  for(const p of [host,guest]){
   await p.locator('canvas').focus();await p.keyboard.press('s',{delay:200});
   await p.waitForFunction(()=>Module._web_read_sram(sym.rcp_series+8+net('local')-1)===0,null,{timeout:15000});
   await enter(p);
  }
  await Promise.all([host,guest].map(p=>p.waitForFunction(()=>read('ui')===5,null,{timeout:45000})));
  console.log('PASS real two-player Grand Prix starts on both devices');
  if(process.env.RCP_RECOVERY_CHECK){
   assert(localRoom && localRoom.setBlocked,'recovery check requires the actual native Room fixture');
   await host.keyboard.down('a');await guest.keyboard.down('a');
   await Promise.all([host,guest].map(p=>p.waitForFunction(()=>read('race_phase')===2,null,{timeout:60000})));
   const lost=pages.indexOf(host),driver=await host.evaluate(()=>net('local'));
   const before=await Promise.all([host,guest].map(p=>p.evaluate(()=>Array.from({length:14},(_,i)=>Module._web_read_sram(sym.rcp_series+i)))));
   localRoom.setBlocked(lost,true);
   await guest.waitForFunction(mask=>net('host')===1 && net('mask')===mask,3^driver,{timeout:10000});
   const position=()=>guest.evaluate(()=>[2,4].map(o=>Module._web_read_sram(sym.phys+o)|Module._web_read_sram(sym.phys+o+1)<<8));
   const a=await position();await guest.waitForTimeout(2200);const b=await position();assert.notDeepEqual(a,b,'replacement host did not drive the disconnected car');
   localRoom.setBlocked(lost,false);
   await host.waitForFunction(()=>recoveryCountdowns.some(n=>n>0),null,{timeout:10000});
   // Screenshot serialization can block the same Playwright dispatcher that
   // carries this isolated relay. Keep it out of the live timing regression.
   if(process.env.RCP_CAPTURE_RECOVERY)await host.screenshot({path:path.join(root,'build/reconnect-countdown.png')});
   await host.waitForFunction(()=>net('mask')===3 && net('countdown')===0 && !net('host'),null,{timeout:10000});
   await guest.waitForFunction(()=>net('host')===1 && net('mask')===3,null,{timeout:10000});
   const counts=await host.evaluate(()=>recoveryCountdowns);for(const n of [3,2,1])assert(counts.includes(n));
   const ownership=await host.evaluate(()=>recoveryOwnership);
   assert(ownership.filter(v=>v.countdown>0).every(v=>v.owned===0),'returning player took control during countdown');
   const after=await Promise.all([host,guest].map(p=>p.evaluate(()=>Array.from({length:14},(_,i)=>Module._web_read_sram(sym.rcp_series+i)))));
   assert.deepEqual(after,before,'GP upgrades/credits changed during recovery');
   assert.equal(localRoom.state.host,1);assert.equal(localRoom.state.reserved,0);
   fs.writeFileSync(path.join(root,'build/live-recovery.json'),JSON.stringify({passed:true,hostRecovery:true,countdowns:counts,ownership,cpuMoved:true,statsPreserved:true,room:localRoom.state},null,2));
   console.log('PASS browser host recovery: CPU takeover, 3/2/1 countdown, driver return, GP stats and replacement host');
  }
  if(process.env.RCP_STREAM_CHECK){
   await host.keyboard.down('a');await guest.keyboard.down('a');await host.waitForTimeout(Number(process.env.RCP_STREAM_MS || 15000));
   const packets=await Promise.all([host,guest].map(p=>p.evaluate(()=>{
    const all=streamPackets.filter(v=>v.at>performance.now()-10000);
    const frames=all.length>1?all[all.length-1].frame-all[0].frame:0;
    const local=all.filter(v=>net('local')===(1<<v.car)).length;
    return {packets:all.length,records:all.reduce((n,v)=>n+v.records,0),localPackets:local,localPerEmulatedSecond:frames?60*local/frames:0,seconds:10,emulatorFrames:frames,packetsPerEmulatedSecond:frames?60*(all.length-1)/frames:0};
   })));
   for(const p of [host,guest])assert(await p.evaluate(()=>read('ui')===5 && net('stage')===3 && !window.firstLinkFailure),'race link failed during sustained stream test');
   assert(packets.every(v=>v.packets>100));
   if(process.env.RCP_RECOVERY_CHECK)assert(packets.every(v=>v.localPerEmulatedSecond>=50),'driver stream cadence regressed after recovery');
   if(process.env.RCP_LOCAL_RELAY){
    assert(packets[0].packetsPerEmulatedSecond>=55,'host UART stream cadence regressed');
    assert(packets[1].packetsPerEmulatedSecond>=55,'guest UART stream cadence regressed');
    assert(packets.every(v=>v.packetsPerEmulatedSecond<=61),'duplicate physics captures consume UART bandwidth');
   }
   console.log('PASS continuous snapshot stream',JSON.stringify(packets));
   fs.writeFileSync(path.join(root,'build/live-stream.json'),JSON.stringify({passed:true,players:2,packets}));
   // Keep the local relay responsive while saving diagnostics. Returning thousands
   // of nested protocol objects through Playwright can monopolize its dispatcher
   // and starve the same test relay that is carrying the live race.
   const diagnosticStarted=performance.now();
   const traces=await Promise.all([host,guest].map(p=>p.evaluate(()=>JSON.stringify({trace:cadenceTrace,packets:streamPackets}))));
   await fs.promises.writeFile(path.join(root,'build/browser-uart-trace.json'),'['+traces.join(',')+']');
   console.log('Diagnostic capture ms',Math.round(performance.now()-diagnosticStarted));
   for(const p of [host,guest])assert(await p.evaluate(()=>read('ui')===5 && net('stage')===3 && !window.firstLinkFailure),'race link failed while saving diagnostics');
  }
  fs.writeFileSync(path.join(root,'build/live-gp.json'),JSON.stringify({passed:true,players:2,gp:true}));
 }finally{
  const finalStates=await Promise.all(pages.map(page=>page.evaluate(()=>({ui:read('ui'),racePhase:read('race_phase'),stage:net('stage'),mask:net('mask'),host:offsets.host===undefined?undefined:net('host'),phase:net('phase'),moduleState:Module._web_net_state?.(),countdowns:window.recoveryCountdowns,ownership:window.recoveryOwnership,status:document.querySelector('#networkStatus').textContent,metrics:Module.uzenetMetrics,firstLinkFailure:window.firstLinkFailure,uartFrames:read('ui')===4?window.uartFrames:undefined})).catch(()=>({closed:true}))));
  fs.writeFileSync(path.join(root,'build/browser-final-states.json'),JSON.stringify(finalStates,null,2));
  for(const value of finalStates)console.log(JSON.stringify(value));
  try{if(localRoom)localRoom.stop();}finally{await browser.close();}
 }
})().catch(e=>{console.error(e);process.exitCode=1;});

