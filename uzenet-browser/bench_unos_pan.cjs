// Actual build 5 AVR/WASM, Room and SymbOS: before/after viewport reuse.
const fs=require('fs'),assert=require('assert/strict');
const {chromium}=require('../build/browser-test-deps/node_modules/playwright');
const root='C:/uzenet-master',base=root+'/build/unos-interaction';
const palette=[[0,0,0],[255,255,255],[184,184,184],[0,36,85]];
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio','--disable-background-timer-throttling','--disable-renderer-backgrounding']});
 const results=[];
 try{
  for(const label of (process.env.ONLY_CODEC?[process.env.ONLY_CODEC]:['baseline','current'])){
   const fixture=JSON.parse(fs.readFileSync(base+`/${label}-ready.json`));
   const context=await browser.newContext({viewport:{width:1100,height:1000}}),page=await context.newPage(),errors=[];
   page.on('pageerror',e=>errors.push(e.message));
   await page.routeWebSocket('**/browser/ws',route=>{
    const server=route.connectToServer();
    route.onMessage(message=>setTimeout(()=>{try{server.send(message);}catch{}},50));
    server.onMessage(message=>setTimeout(()=>{try{route.send(message);}catch{}},50));
   });
   await page.request.post(new URL('/test/reset',fixture.url).href);
   await page.goto(fixture.url);await page.waitForFunction(()=>typeof Module!=='undefined' && Module.ready);
   const symbols=JSON.parse(fs.readFileSync(root+'/build/unos-stream/symbols-5.json'));
   await page.evaluate(s=>window.sym=s,symbols);
   await page.locator('#rom').setInputFiles(root+'/client-programs/UNOS/default/UNOS.UZE');
   await page.waitForFunction(()=>document.querySelector('#status').textContent.startsWith('Loaded'),null,{timeout:120000});
   await page.locator('#online').click();
   await page.waitForFunction(()=>Module._web_read_sram(sym.state)===10,null,{timeout:120000});
   async function guest(){
    const data=await(await page.request.get(new URL('/test/guest',fixture.url).href)).body();
    if(data.length!==65044)return null;
    const lookup=Array.from({length:256},(_,j)=>{
     const c=data.readUInt32LE(20+j*4),rgb=[c>>>16&255,c>>>8&255,c&255];
     const ds=palette.map(p=>p.reduce((s,v,k)=>s+(v-rgb[k])**2,0));return ds.indexOf(Math.min(...ds));
    });return Uint8Array.from(data.subarray(1044),b=>lookup[b]);
   }
   async function state(){return page.evaluate(()=>{
    const u16=a=>Module._web_read_sram(a)|(Module._web_read_sram(a+1)<<8);
    return {fb:Array.from({length:9920},(_,i)=>Module._web_read_spiram(i)),
     state:Module._web_read_sram(sym.state),fault:Module._web_read_sram(sym.uos_uart_faults),spi:Module._web_read_sram(sym.uos_spi_faults),
     recoveries:u16(sym.uos_link_recoveries),peak:u16(sym.uos_uart_peak),pan:[Module._web_read_sram(sym.pan_x),Module._web_read_sram(sym.pan_y)],
     received:u16(sym.uos_stream_received),applied:u16(sym.uos_stream_applied),metrics:{...Module.uzenetMetrics}};
   });}
   async function settle(px,py,ready=false){
    const deadline=Date.now()+60000;let last,stable=0;
    while(Date.now()<deadline){
     await page.waitForTimeout(80);const pixels=await guest();if(!pixels)continue;
     if(ready){let n=0;for(let y=0;y<16;y++)for(let x=64;x<90;x++)n+=pixels[y*320+x]===1;if(n<=40)continue;}
     const s=await state();assert.equal(s.state,10,JSON.stringify(s));assert.equal(s.fault|s.spi|s.recoveries,0,JSON.stringify(s));
     let mismatch=0;
     for(let y=0;y<160;y++)for(let x=0;x<248;x++){
      if(x>=124&&x<132&&y>=80&&y<90)continue;
      if(((s.fb[y*62+(x>>2)]>>>((3-(x&3))*2))&3)!==pixels[(y+py)*320+x+px])mismatch++;
     }
     last={mismatch,pan:s.pan,received:s.received,applied:s.applied};
     if(!mismatch&&s.pan[0]===px/8&&s.pan[1]===py/8&&s.received===s.applied){if(++stable===2)return s;}else stable=0;
    }throw new Error(label+' viewport did not converge '+JSON.stringify(last));
   }
   await settle(0,0,true);await page.locator('canvas').focus();
   for(const [scene,keys,px,py] of [['horizontal',['Enter'],72,0],['vertical',['Tab'],72,40],['diagonal',['Enter','Tab'],0,0]]){
    const before=await state(),start=Date.now();
    for(const key of keys)await page.keyboard.press(key,{delay:80});
    const after=await settle(px,py);
    const row={codec:label,scene,added_rtt_ms:100,ms:Date.now()-start,received_bytes:after.metrics.received-before.metrics.received,peak:after.peak};
    results.push(row);console.log(row);
   }
   // Several changes before the previous redraw can finish, then exact final crop.
   for(const key of ['Enter','Tab','Enter','Tab','Enter','Tab'])await page.keyboard.press(key,{delay:40});
   await settle(72,40);assert.deepEqual(errors,[]);
   await page.screenshot({path:base+`/pan-${label}.png`});
   await context.close();
   fs.writeFileSync(base+'/browser-panning.json',JSON.stringify(results,null,2));
  }
 }finally{await browser.close();}
 console.log('PASS: real browser pan/rapid reversals, exact guest crops, zero faults/recoveries');
})().catch(e=>{console.error(e);process.exitCode=1;});
