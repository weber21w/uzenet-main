const fs=require('fs'),assert=require('assert/strict');
const {chromium}=require('../build/browser-test-deps/node_modules/playwright');
const root='C:/uzenet-master',base=process.env.UNOS_TEST_OUTPUT||root+'/build/unos-native';
const font=Array.from(fs.readFileSync(root+'/client-programs/UNOS/gfx/font5x7.inc','utf8').matchAll(/\{([^}]+)\}/g),m=>m[1].split(',').map(v=>parseInt(v.trim(),16)));
(async()=>{
 const fixture=JSON.parse(fs.readFileSync(process.env.UNOS_FIXTURE_READY||base+'/browser-ready.json'));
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
  await page.waitForFunction(()=>Module._web_read_sram(sym.state)===10,null,{timeout:120000});
  await page.locator('canvas').focus();
  const frames=async n=>{const f=await page.evaluate(()=>Module._main_web_frame_count());await page.waitForFunction(t=>Module._main_web_frame_count()>=t,f+n,{timeout:30000});};
  async function press(key){await page.keyboard.press(key,{delay:100});await frames(3);}
  async function switchDesktop(expected){
   await page.keyboard.down('Enter');await page.keyboard.down('Tab');await frames(5);
   await page.keyboard.up('Tab');await page.keyboard.up('Enter');await frames(3);
   await page.waitForFunction(e=>Module._web_read_sram(sym.backend)===e&&Module._web_read_sram(sym.state)===10,expected,{timeout:30000});
  }
  // Use both established VMs on the way to native apps; existing service limits
  // must allow the much smaller native workspace alongside the two guests.
  await switchDesktop(1);await switchDesktop(2);console.log('Native desktop connected');
  async function state(){return page.evaluate(()=>{
   const u16=a=>Module._web_read_sram(a)|(Module._web_read_sram(a+1)<<8);
   return {fb:Array.from({length:9920},(_,i)=>Module._web_read_spiram(i)),x:u16(sym.cursor_x),y:u16(sym.cursor_y),
    state:Module._web_read_sram(sym.state),fault:Module._web_read_sram(sym.uos_uart_faults)|Module._web_read_sram(sym.uos_spi_faults),
    recoveries:u16(sym.uos_link_recoveries),received:u16(sym.uos_stream_received),applied:u16(sym.uos_stream_applied)};
  });}
  function decode(s){
   const pixel=(x,y)=>(s.fb[y*62+(x>>2)]>>>((3-(x&3))*2))&3;
   return Array.from({length:20},(_,row)=>Array.from({length:31},(_,col)=>{
    const x=col*8,y=row*8,bg=pixel(x,y);const glyph=Array(5).fill(0);
    for(let gx=0;gx<5;gx++)for(let gy=0;gy<7;gy++)if(pixel(x+gx+1,y+gy)!==bg)glyph[gx]|=1<<gy;
    const c=font.findIndex(g=>g.every((v,i)=>v===glyph[i]));return c<0?'?':String.fromCharCode(c+32);
   }).join(''));
  }
  async function waitText(row,text){
   let last;const deadline=Date.now()+30000;
   while(Date.now()<deadline){
    await page.waitForTimeout(100);const s=await state();assert.equal(s.fault|s.recoveries,0,JSON.stringify(s));
    last=decode(s);if(s.applied===s.received&&last[row].includes(text))return;
   }throw new Error('Missing '+JSON.stringify(text)+' on row '+row+'; '+JSON.stringify(last));
  }
  async function waitAnyText(text){
   let last;const deadline=Date.now()+30000;
   while(Date.now()<deadline){
    await page.waitForTimeout(100);const s=await state();assert.equal(s.fault|s.recoveries,0);
    last=decode(s);if(s.applied===s.received&&last.some(row=>row.includes(text)))return;
   }throw new Error('Missing '+JSON.stringify(text)+'; '+JSON.stringify(last));
  }
  async function move(x,y){
   for(let axis=0;axis<2;axis++)for(let tries=0;tries<120;tries++){
    const s=await state(),delta=[x-s.x,y-s.y][axis];if(Math.abs(delta)<=2)break;
    const key=axis?(delta>0?'ArrowDown':'ArrowUp'):(delta>0?'ArrowRight':'ArrowLeft');
    await page.keyboard.down(key);await frames(Math.min(6,Math.abs(delta)));await page.keyboard.up(key);await frames(2);
    if(tries===119)throw new Error('Pointer did not reach target');
   }
  }
  async function click(x,y){await move(x,y);await press('s');}
  await move(238,149);await waitText(0,'UNOS / SERVER WORKSPACE');console.log('Native screen converged');
  const existing=await(await page.request.get(new URL('/test/native-files',fixture.url).href)).json();
  let index=1;while(existing['note'+String(index).padStart(3,'0')+'.txt'])index++;
  const name='note'+String(index).padStart(3,'0')+'.txt';
  await click(8,12);await move(238,149);await waitText(4,'Filename:');
  await press('q');await waitText(2,name);console.log('New file',name);
  await press('w');await press('w');await press('q');await press('w');
  await press('Enter'); // native Start=save, never pan
  const files=await(await page.request.get(new URL('/test/native-files',fixture.url).href)).json();
  assert.equal(files[name],'AA\nA');console.log('Saved typed text');
  await move(238,149);await waitText(19,'Saved '+name);
  await press('Tab');await waitText(3,'Name');
  await click(16,(4+Object.keys(files).sort().indexOf(name))*8+3);await press('q');await move(238,149);
  await waitText(4,'AA');await waitText(5,'A');console.log('Reopened saved file');
  // Onscreen keyboard permits lowercase/punctuation using only the pointer.
  await click(17*8+2,12);await click(3*8+2,15*8+3); // ASCII 97 = 'a'
  await press('Enter');await move(238,149);
  const saved=await(await page.request.get(new URL('/test/native-files',fixture.url).href)).json();
  assert.equal(saved[name],'aAA\nA');
  await waitText(19,'Saved '+name);
  await page.screenshot({path:base+'/browser-native.png'});
  if(process.env.UNOS_LYNX_TEST==='1'){
   await click(29*8+3,12);await move(238,149);await waitText(0,'UNOS WEB / LYNX');
   await waitAnyText('WEB VIA RAW TEXT');console.log('Custom Lynx raw text reached actual AVR framebuffer');
   await click(21*8+3,12);await move(238,149);await waitAnyText('SECOND RAW PAGE');
   await click(6*8+3,12);await move(238,149);await waitAnyText('WEB VIA RAW TEXT');
   await click(16*8+3,12);await click(21*8+3,12);await move(238,149);await waitAnyText('Form');
   await press('w');await click(16*8+3,12);await click(21*8+3,12);await move(238,149);
   await waitAnyText('FORM SUBMITTED q=A');
   await page.screenshot({path:base+'/browser-lynx.png'});
   await click(29*8+3,12);await move(238,149);await waitText(0,'UNOS / SERVER WORKSPACE');
   const after=await(await page.request.get(new URL('/test/native-files',fixture.url).href)).json();assert.equal(after[name],saved[name]);
   console.log('PASS: custom Lynx link/back/form through real browser joypad, native TEXT and existing Build 7 ROM; editor buffer preserved');
  }
  const final=await state();assert.equal(final.fault|final.recoveries,0);assert.deepEqual(errors,[]);
  // Return to the same SymbOS session without an ESP reset.
  await switchDesktop(0);
  fs.writeFileSync(base+'/browser-result.json',JSON.stringify({native:true,lynx:process.env.UNOS_LYNX_TEST==='1',source:[248,160],saved,uartFaults:final.fault,recoveries:final.recoveries,staticSram:2857},null,2));
  console.log('PASS: real browser AVR/ESP/Room/native TEXT rendering, joypad new/edit/save/reopen, lowercase onscreen keys, three desktop switch, zero faults');
 }catch(e){
  console.log(await page.evaluate(()=>Object.fromEntries(['state','backend','uos_link_recoveries','uos_stream_error','uos_uart_faults'].map(n=>[n,Module._web_read_sram(sym[n])]))).catch(()=>({})));
  await page.screenshot({path:base+'/browser-failed.png'}).catch(()=>{});throw e;
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
