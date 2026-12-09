const fs=require('fs'),assert=require('assert/strict');
const {chromium}=require('../build/browser-test-deps/node_modules/playwright');
const root='C:/uzenet-master',base=root+'/build/geos128',palette=[[0,0,0],[255,255,255],[184,184,184],[0,36,85]];
(async()=>{
 const fixture=JSON.parse(fs.readFileSync(base+'/browser-ready.json'));
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio','--disable-background-timer-throttling','--disable-renderer-backgrounding']});
 const page=await browser.newPage({viewport:{width:1100,height:1000}}),errors=[];page.on('pageerror',e=>errors.push(e.message));
 try{
  await page.request.post(new URL('/test/reset',fixture.url).href);
  await page.goto(fixture.url);await page.waitForFunction(()=>typeof Module!=='undefined'&&Module.ready);
  const symbols=(await(await page.request.get(new URL('/test/info',fixture.url).href)).json()).symbols;
  await page.evaluate(s=>window.sym=s,symbols);
  await page.locator('#rom').setInputFiles(root+'/client-programs/UNOS/default/UNOS.UZE');
  await page.waitForFunction(()=>document.querySelector('#status').textContent.startsWith('Loaded'),null,{timeout:120000});
  await page.locator('#online').click();
  const u16=async name=>page.evaluate(n=>Module._web_read_sram(sym[n])|(Module._web_read_sram(sym[n]+1)<<8),name);
  await page.waitForFunction(()=>Module._web_read_sram(sym.state)===10,null,{timeout:120000});
  console.log('Connected to SymbOS');await page.locator('canvas').focus();
  async function switchDesktop(expected){
   await page.keyboard.down('Enter');await page.keyboard.down('Tab');await page.waitForTimeout(100);
   await page.keyboard.up('Tab');await page.keyboard.up('Enter');
   await page.waitForFunction(e=>Module._web_read_sram(sym.backend)===e&&Module._web_read_sram(sym.state)===10,expected,{timeout:30000});
  }
  await switchDesktop(1);console.log('Switched to GEOS128');
  async function guest(){
   const data=await(await page.request.get(new URL('/test/guest?profile=geos128',fixture.url).href)).body();
   if(data.length!==129044)return null;
   const lookup=Array.from({length:256},(_,i)=>{
    const c=data.readUInt32LE(20+i*4),rgb=[c>>>16&255,c>>>8&255,c&255],d=palette.map(p=>p.reduce((s,v,j)=>s+(v-rgb[j])**2,0));return d.indexOf(Math.min(...d));
   });return {data,pixels:Uint8Array.from(data.subarray(1044),b=>lookup[b]),ready:!!(data.readUInt32LE(16)&0x40000000)};
  }
  async function converge(px,py){
   const deadline=Date.now()+120000;let last;
   while(Date.now()<deadline){
    await page.waitForTimeout(100);const g=await guest();if(!g||!g.ready)continue;
    const state=await page.evaluate(()=>{
     const u16=a=>Module._web_read_sram(a)|(Module._web_read_sram(a+1)<<8);
     return {fb:Array.from({length:9920},(_,i)=>Module._web_read_spiram(i)),x:u16(sym.cursor_x),y:u16(sym.cursor_y),
      state:Module._web_read_sram(sym.state),fault:Module._web_read_sram(sym.uos_uart_faults)|Module._web_read_sram(sym.uos_spi_faults),recoveries:u16(sym.uos_link_recoveries),
      received:u16(sym.uos_stream_received),applied:u16(sym.uos_stream_applied),pan:[Module._web_read_sram(sym.pan_x),Module._web_read_sram(sym.pan_y)]};
    });
    assert.equal(state.fault|state.recoveries,0,JSON.stringify(state));assert.equal(state.state,10);
    let mismatch=0;
    for(let y=0;y<160;y++)for(let x=0;x<248;x++){
     if(x>=state.x&&x<state.x+8&&y>=state.y&&y<state.y+10)continue;
     if(((state.fb[y*62+(x>>2)]>>>((3-(x&3))*2))&3)!==g.pixels[(y+py)*640+x+px])mismatch++;
    }
    last={mismatch,pan:state.pan,received:state.received,applied:state.applied};
    if(!mismatch && state.pan[0]*8===px && state.pan[1]*8===py && state.received===state.applied)return;
   }throw new Error('GEOS viewport did not converge '+JSON.stringify(last));
  }
  await converge(0,0);console.log('PASS: native 80-column GEOS128 pixels match browser AVR viewport');
  for(const x of [96,192,288,392,0]){await page.keyboard.press('Enter',{delay:100});await converge(x,0);}
  await page.keyboard.press('Tab',{delay:100});await converge(0,40);
  await page.keyboard.press('Tab',{delay:100});await converge(0,0);
  // Drive the actual joypad pointer and open GEOS's File menu.
  const frames=async n=>{const f=await page.evaluate(()=>Module._main_web_frame_count());await page.waitForFunction(t=>Module._main_web_frame_count()>=t,f+n,{timeout:30000});};
  for(let axis=0;axis<2;axis++)for(let tries=0;tries<80;tries++){
   const pos=await page.evaluate(()=>[sym.cursor_x,sym.cursor_y].map(a=>Module._web_read_sram(a)|(Module._web_read_sram(a+1)<<8)));
   const delta=[48,6][axis]-pos[axis];if(Math.abs(delta)<=2)break;
   const key=axis?(delta>0?'ArrowDown':'ArrowUp'):(delta>0?'ArrowRight':'ArrowLeft');
   await page.keyboard.down(key);await frames(Math.min(4,Math.abs(delta)));await page.keyboard.up(key);await frames(2);
   if(tries===79)throw new Error('Pointer did not reach GEOS File menu');
  }
  await page.waitForTimeout(500);const before=(await guest()).pixels;
  await page.keyboard.press('s',{delay:150});await page.waitForTimeout(700);
  const opened=(await guest()).pixels;
  assert.ok(opened.reduce((n,b,i)=>n+(b!==before[i]),0)>1000,'Real browser click did not open GEOS File menu');
  await converge(0,0);
  console.log('PASS: actual browser D-pad pointer and primary click opened GEOS File menu');
  await page.screenshot({path:base+'/browser-geos128.png'});
  console.log('PASS: full 640x200 guest is reachable through native-pixel panning, zero UART/SPI faults');
  await switchDesktop(2);await switchDesktop(0);await page.waitForTimeout(3000);
  assert.equal(await u16('uos_link_recoveries'),0);
  assert.deepEqual(errors,[]);
  fs.writeFileSync(base+'/browser-result.json',JSON.stringify({state:10,geos128:true,source:[640,200],viewport:[248,160],recoveries:0,baud:await page.evaluate(()=>Module._web_uart_baud())},null,2));
  console.log('PASS: browser switched back to SymbOS without resetting ESP or replacing the other guest');
 }catch(e){
  console.log('Failure state',await page.evaluate(()=>({network:document.querySelector('#networkStatus').textContent,
   debug:Object.fromEntries(['state','backend','switch_pending','uos_link_failure_state','uos_link_failure_reason','uos_link_recoveries','uos_uart_faults','uos_stream_error'].map(n=>[n,Module._web_read_sram(sym[n])]))})).catch(()=>({})));
  await page.screenshot({path:base+'/browser-failed.png'}).catch(()=>{});throw e;
 }
 finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
