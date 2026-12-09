const fs=require('fs'),assert=require('assert/strict');
const {chromium}=require('../build/browser-test-deps/node_modules/playwright');
const root='C:/uzenet-master';
(async()=>{
 const fixture=JSON.parse(fs.readFileSync(root+'/build/unos-gui/browser-ready.json'));
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--disable-background-timer-throttling','--disable-renderer-backgrounding','--mute-audio']});
 const context=await browser.newContext({viewport:{width:1150,height:1000}});
 const page=await context.newPage();const errors=[];page.on('pageerror',e=>errors.push(e.message));
 page.on('websocket',ws=>{console.log('WebSocket',ws.url());ws.on('socketerror',e=>console.log('WebSocket error',e));});
 await page.addInitScript(()=>{
  const Original=window.WebSocket;window.socketEvents=[];
  window.WebSocket=class extends Original{constructor(...a){super(...a);this.addEventListener('close',e=>socketEvents.push({url:a[0],code:e.code,reason:e.reason}));}};
 });
 try{
  await page.request.post(new URL('/test/reset',fixture.url).href);
  await page.goto(fixture.url);await page.waitForFunction(()=>typeof Module!=='undefined' && Module.ready);
  console.log('Browser emulator ready');
  const {symbols}=await (await page.request.get(new URL('/test/info',fixture.url).href)).json();
  await page.evaluate(s=>window.sym=s,symbols);
  await page.locator('#rom').setInputFiles(root+'/client-programs/UNOS/default/UNOS.UZE');
  await page.waitForFunction(()=>document.querySelector('#status').textContent.startsWith('Loaded'),null,{timeout:120000});
  console.log('Browser loaded UNOS');
  await page.locator('#online').click();
  await page.waitForFunction(()=>document.querySelector('#networkStatus').textContent.includes('UNOS remote desktop'),null,{timeout:30000});
  await page.waitForFunction(()=>Module._web_read_sram(sym.state)===10,null,{timeout:120000});
  console.log('PASS: browser AVR bootloader/AT bootstrap, exact baud, MAC, authenticated WebSocket, TLS Room, GUI session');
  await page.waitForFunction(()=>Module.uzenetMetrics.received>12000,null,{timeout:180000});
  await page.waitForTimeout(10000);
  const before=await page.evaluate(()=>Array.from({length:9920},(_,i)=>Module._web_read_spiram(i)));
  const guest=await (await page.request.get(new URL('/test/guest',fixture.url).href)).body();
  assert.equal(guest.length,65044);
  const palette=[[0,0,0],[255,255,255],[184,184,184],[0,36,85]];
  const mapping=Array.from({length:256},(_,i)=>{
   const c=guest.readUInt32LE(20+i*4),rgb=[(c>>>16)&255,(c>>>8)&255,c&255];
   const d=palette.map(p=>p.reduce((s,v,j)=>s+(v-rgb[j])**2,0));return d.indexOf(Math.min(...d));
  });
  const mismatches=[];
  for(let y=0;y<160;y++)for(let x=0;x<248;x++){
   if(x>=124&&x<132&&y>=80&&y<90)continue;
   const a=(before[y*62+(x>>2)]>>>((3-(x&3))*2))&3,b=mapping[guest[1044+y*320+x]];
   if(a!==b)mismatches.push([x,y]);
  }
  assert.equal(mismatches.length,0,JSON.stringify(mismatches.slice(0,10)));
  assert.equal(await page.evaluate(()=>Module._web_read_sram(sym.uos_uart_faults)),0);
  assert.equal(await page.evaluate(()=>Module._web_read_sram(sym.uos_spi_faults)),0);
  await page.screenshot({path:root+'/build/unos-gui/browser.png'});
  assert.deepEqual(errors,[]);
  console.log('PASS: real browser 2bpp framebuffer matches live SymbOS viewport, zero UART/SPI faults');
  // Move using actual browser joypad controls, then double-click Wordpad.
  const frames=async n=>{
   const frame=await page.evaluate(()=>Module._main_web_frame_count());
   await page.waitForFunction(f=>Module._main_web_frame_count()>=f,frame+n,{timeout:30000});
  };
  const pointer=()=>page.evaluate(()=>[sym.cursor_x,sym.cursor_y].map(a=>Module._web_read_sram(a)|(Module._web_read_sram(a+1)<<8)));
  await page.locator('canvas').focus();
  for(let axis=0;axis<2;axis++)for(let attempts=0;attempts<60;attempts++){
   const xy=await pointer(),delta=[76,8][axis]-xy[axis];if(Math.abs(delta)<=3)break;
   const key=axis?(delta>0?'ArrowDown':'ArrowUp'):(delta>0?'ArrowRight':'ArrowLeft');
   await page.keyboard.down(key);await frames(Math.min(4,Math.abs(delta)));await page.keyboard.up(key);await frames(2);
   if(attempts===59)throw new Error('Browser pointer did not reach Wordpad');
  }
  const xy=await pointer();assert.ok(Math.abs(xy[0]-76)<=3 && Math.abs(xy[1]-8)<=3,JSON.stringify(xy));
  const guestPixels=async()=>{
   const data=await (await page.request.get(new URL('/test/guest',fixture.url).href)).body();
   return data.subarray(1044);
  };
  const desktop=await guestPixels();
  await page.keyboard.press('s',{delay:60});await page.waitForTimeout(40);
  await page.keyboard.press('s',{delay:60});await page.waitForTimeout(2500);
  const opened=await guestPixels();
  assert.ok(opened.reduce((n,b,i)=>n+(b!==desktop[i]),0)>1000,'Remote Wordpad did not open');
  // W maps SNES X and sends chosen A; separate presses must type three times.
  for(let i=0;i<3;i++){await page.keyboard.press('w',{delay:120});await page.waitForTimeout(200);}
  await page.waitForTimeout(2500);
  const typed=await guestPixels();
  assert.ok(typed.reduce((n,b,i)=>n+(b!==opened[i]),0)>10,'Remote keys did not reach Wordpad');
  await page.screenshot({path:root+'/build/unos-gui/browser-wordpad.png'});
  console.log('PASS: actual browser D-pad pointer, remote double-click and three character presses changed Wordpad');
  const result=await page.evaluate(()=>({state:Module._web_read_sram(sym.state),baud:Module._web_uart_baud(),metrics:Module.uzenetMetrics}));
  fs.writeFileSync(root+'/build/unos-gui/browser-result.json',JSON.stringify(result,null,2));
  assert.equal(result.state,10);console.log(result);
 }catch(error){
  await page.screenshot({path:root+'/build/unos-gui/browser-failed.png'}).catch(()=>{});
  console.log('Browser failure details',await page.evaluate(()=>({status:document.querySelector('#status')?.textContent,network:document.querySelector('#networkStatus')?.textContent,state:window.sym&&Module._web_read_sram(sym.state),metrics:Module.uzenetMetrics,sockets:window.socketEvents})).catch(()=>({})),errors);
  throw error;
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
