const fs=require('fs'),assert=require('assert/strict');
const {chromium}=require('../build/browser-test-deps/node_modules/playwright');
const root='C:/uzenet-master',base=root+'/build/unos-stream';
const fixture=JSON.parse(fs.readFileSync(base+'/browser-ready.json'));
const palette=[[0,0,0],[255,255,255],[184,184,184],[0,36,85]];
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio','--disable-background-timer-throttling','--disable-renderer-backgrounding']});
 const results=[];
 try{
  for(const build of (process.env.ONLY_BUILD?[Number(process.env.ONLY_BUILD)]:[4,5])){
   const context=await browser.newContext({viewport:{width:1100,height:1000}}),page=await context.newPage();
   const errors=[];page.on('pageerror',e=>errors.push(e.message));
   // Fixed 100 ms round-trip delay, independently pipelined in each direction.
   await page.routeWebSocket('**/browser/ws',route=>{
    const server=route.connectToServer();
    route.onMessage(message=>setTimeout(()=>{try{server.send(message);}catch{}},50));
    server.onMessage(message=>setTimeout(()=>{try{route.send(message);}catch{}},50));
   });
   await page.request.post(new URL('/test/reset',fixture.url).href);
   await page.goto(fixture.url);await page.waitForFunction(()=>typeof Module!=='undefined' && Module.ready);
   const symbols=JSON.parse(fs.readFileSync(base+`/symbols-${build}.json`));
   await page.evaluate(s=>window.sym=s,symbols);
   await page.locator('#rom').setInputFiles(build===4?base+'/before/client/default/UNOS.UZE':root+'/client-programs/UNOS/default/UNOS.UZE');
   await page.waitForFunction(()=>document.querySelector('#status').textContent.startsWith('Loaded'),null,{timeout:120000});
   await page.locator('#online').click();
   try{await page.waitForFunction(()=>Module._web_read_sram(sym.state)===10,null,{timeout:120000});}
   catch(error){
    console.log('ONLINE FAILURE',await page.evaluate(()=>({state:Module._web_read_sram(sym.state),faults:Module._web_read_sram(sym.uos_uart_faults),network:document.querySelector('#networkStatus').textContent,metrics:Module.uzenetMetrics})));
    await page.screenshot({path:base+`/bench-failed-${build}.png`});throw error;
   }
   console.log('ONLINE build',build);
   let readyAt=0,onlineAt=Date.now(),last={},complete=false;
   for(let i=0;i<300;i++){
    await page.waitForTimeout(100);
    const guest=await (await page.request.get(new URL('/test/guest',fixture.url).href)).body();
    if(guest.length!==65044)continue;
    const mapping=Array.from({length:256},(_,j)=>{
     const c=guest.readUInt32LE(20+j*4),rgb=[c>>>16&255,c>>>8&255,c&255];
     const d=palette.map(p=>p.reduce((s,v,k)=>s+(v-rgb[k])**2,0));return d.indexOf(Math.min(...d));
    });
    const pixels=Array.from(guest.subarray(1044),b=>mapping[b]);
    if(new Set(pixels).size<3)continue;
    if(!readyAt)readyAt=Date.now();
    const state=await page.evaluate(()=>({fb:Array.from({length:9920},(_,i)=>Module._web_read_spiram(i)),
     faults:Module._web_read_sram(sym.uos_uart_faults),spi:Module._web_read_sram(sym.uos_spi_faults),metrics:{...Module.uzenetMetrics}}));
    let mismatch=0;
    for(let y=0;y<160;y++)for(let x=0;x<248;x++){
     if(x>=124&&x<132&&y>=80&&y<90)continue;
     if(((state.fb[y*62+(x>>2)]>>>((3-(x&3))*2))&3)!==pixels[y*320+x])mismatch++;
    }
    last={mismatch,faults:state.faults,spi:state.spi};
    if(i%20===0)console.log('progress',build,last);
    if(!mismatch){
     const result={build,added_rtt_ms:100,desktop_ms_from_guest_ready:Date.now()-readyAt,desktop_ms_from_online:Date.now()-onlineAt,...last,metrics:state.metrics};
     results.push(result);fs.writeFileSync(base+`/bench-result-${build}.json`,JSON.stringify(result,null,2));console.log('RESULT',result);complete=true;break;
    }
   }
   await page.screenshot({path:base+`/bench-build${build}.png`});
   assert.ok(complete,JSON.stringify(last));assert.equal(last.faults,0);assert.equal(last.spi,0);assert.deepEqual(errors,[]);
   await context.close();
  }
 }finally{await browser.close();}
 fs.writeFileSync(base+'/browser-benchmark.json',JSON.stringify(results,null,2));
 if(results.length===2)console.log('Speedup:',results[0].desktop_ms_from_guest_ready/Math.max(1,results[1].desktop_ms_from_guest_ready));
})().catch(e=>{console.error(e);process.exitCode=1;});
