const fs=require('fs'),assert=require('assert/strict');
const {chromium}=require('../build/browser-test-deps/node_modules/playwright');
const root='C:/uzenet-master',base=root+'/build/unos-radio';
const radioOnly=process.env.UNOS_RADIO_ONLY==='1';
const font=Array.from(fs.readFileSync(root+'/client-programs/UNOS/gfx/font5x7.inc','utf8').matchAll(/\{([^}]+)\}/g),m=>m[1].split(',').map(v=>parseInt(v.trim(),16)));
(async()=>{
 const fixture=JSON.parse(fs.readFileSync(process.env.UNOS_FIXTURE_READY||base+'/browser-ready.json'));
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio','--disable-background-timer-throttling','--disable-renderer-backgrounding']});
 const page=await browser.newPage({viewport:{width:1100,height:1000}}),errors=[];page.on('pageerror',e=>errors.push(e.message));
 try{
  await page.goto(fixture.url);await page.waitForFunction(()=>typeof Module!=='undefined'&&Module.ready);
  const symbols=(await(await page.request.get(new URL('/test/info',fixture.url).href)).json()).symbols;
  await page.evaluate(s=>window.sym=s,symbols);
  await page.locator('#rom').setInputFiles(root+'/client-programs/UNOS/default/UNOS.UZE');
  await page.waitForFunction(()=>document.querySelector('#status').textContent.startsWith('Loaded'),null,{timeout:120000});
  await page.locator('canvas').focus();
  await page.waitForFunction(()=>Module._web_read_sram(sym.backend)===2&&Module._web_read_sram(sym.state)>=1,null,{timeout:30000});
  const byte=async n=>page.evaluate(n=>Module._web_read_sram(sym[n]),n);
  const frames=async n=>{const f=await page.evaluate(()=>Module._main_web_frame_count());await page.waitForFunction(t=>Module._main_web_frame_count()>=t,f+n,{timeout:30000});};
  const idle=async()=>page.waitForFunction(()=>Module._web_read_sram(sym.job)===0,null,{timeout:30000});
  async function press(key){await idle();await page.keyboard.press(key,{delay:100});await frames(3);await idle();}
  async function state(){return page.evaluate(()=>{
   const u16=a=>Module._web_read_sram(a)|(Module._web_read_sram(a+1)<<8);
   return {fb:Array.from({length:9920},(_,i)=>Module._web_read_spiram(i)),x:u16(sym.cursor_x),y:u16(sym.cursor_y),
    state:Module._web_read_sram(sym.state),backend:Module._web_read_sram(sym.backend),job:Module._web_read_sram(sym.job),
    fault:Module._web_read_sram(sym.uos_uart_faults)|Module._web_read_sram(sym.uos_spi_faults),recoveries:u16(sym.uos_link_recoveries),
    received:u16(sym.uos_stream_received),applied:u16(sym.uos_stream_applied)};
  });}
  function pixel(s,x,y){return (s.fb[y*62+(x>>2)]>>>((3-(x&3))*2))&3;}
  function text(s,x,y,n,spacing=6,fg=0){
   let result='';for(let i=0;i<n;i++){
    const g=Array(5).fill(0);for(let gx=0;gx<5;gx++)for(let gy=0;gy<7;gy++)if(pixel(s,x+i*spacing+gx,y+gy)===fg)g[gx]|=1<<gy;
    const c=font.findIndex(v=>v.every((v,j)=>v===g[j]));result+=c<0?'?':String.fromCharCode(c+32);
   }return result;
  }
  async function move(x,y){
   await idle();
   for(let axis=0;axis<2;axis++)for(let tries=0;tries<120;tries++){
    const s=await state(),delta=[x-s.x,y-s.y][axis];if(Math.abs(delta)<=2)break;
    const key=axis?(delta>0?'ArrowDown':'ArrowUp'):(delta>0?'ArrowRight':'ArrowLeft');
    await page.keyboard.down(key);await frames(Math.min(5,Math.abs(delta)));await page.keyboard.up(key);await frames(2);await idle();
    if(tries===119)throw new Error('Pointer did not reach target');
   }
  }
  async function click(x,y){await move(x,y);await press('s');}
  async function start(){await press('Enter');assert.equal(await byte('menu'),1);}
  async function chooseRemote(index){await start();await move(50,78);assert.equal(await byte('submenu'),1);await click(145,78+index*12);}
  async function home(){await start();await click(50,54);await idle();assert.equal(await byte('wanted'),0);assert.equal(text(await state(),8,3,4),'UNOS');}
  async function runtime(){return (await(await page.request.get(new URL('/test/runtime',fixture.url).href)).json());}
  await idle();assert.equal(text(await state(),8,3,4),'UNOS');
  await start();await move(50,78);
  assert.equal(text(await state(),116,74,4),'GEOS');assert.equal(text(await state(),116,86,6),'SymbOS');assert.equal(text(await state(),116,98,4),'Lynx');
  await page.screenshot({path:base+'/offline-menu.png'});
  await press('Enter');await idle();
  assert.equal((await runtime()).guests,0);console.log('PASS: native desktop and Remote submenu are usable before connecting');
  await page.locator('#online').click();await page.locator('canvas').focus();
  await page.waitForFunction(()=>Module._web_read_sram(sym.state)===12,null,{timeout:120000});await idle();
  assert.equal((await runtime()).guests,0);assert.equal(text(await state(),8,3,4),'UNOS');
  console.log('PASS: background transport connected without opening a VM or replacing the native desktop');
  async function guest(profile){
   const data=await(await page.request.get(new URL('/test/guest?profile='+profile,fixture.url).href)).body();
   if(data.length!==(profile==='geos128'?129044:65044))return null;
   const palette=[[0,0,0],[255,255,255],[184,184,184],[0,36,85]],lookup=Array.from({length:256},(_,i)=>{
    const c=data.readUInt32LE(20+i*4),rgb=[c>>>16&255,c>>>8&255,c&255],d=palette.map(p=>p.reduce((s,v,j)=>s+(v-rgb[j])**2,0));return d.indexOf(Math.min(...d));
   });return {pixels:Uint8Array.from(data.subarray(1044),b=>lookup[b]),ready:profile!=='geos128'||!!(data.readUInt32LE(16)&0x40000000)};
  }
  async function converge(profile,width){
   const deadline=Date.now()+120000;let last;
   while(Date.now()<deadline){
    await page.waitForTimeout(100);const g=await guest(profile);if(!g||!g.ready)continue;
    const s=await state();assert.equal(s.fault|s.recoveries,0);let mismatch=0;
    for(let y=0;y<160;y++)for(let x=0;x<248;x++){
     if(x>=s.x&&x<s.x+8&&y>=s.y&&y<s.y+10)continue;
     if(pixel(s,x,y)!==g.pixels[y*width+x])mismatch++;
    }
    last={mismatch,state:s.state,job:s.job,received:s.received,applied:s.applied};
    if(!mismatch&&s.state===10&&!s.job&&s.received===s.applied)return;
   }throw new Error('Remote did not converge '+profile+JSON.stringify(last));
  }
  if(!radioOnly){
  await chooseRemote(0);await converge('geos128',640);console.log('PASS: Start > Remote > GEOS matches native VDC pixels');
  await start();await move(50,78);await page.screenshot({path:base+'/remote-menu.png'});
  await press('Enter');await converge('geos128',640);console.log('PASS: remote menu save-under restores the live streamed screen');
  await home();await chooseRemote(1);await converge('symbos',320);console.log('PASS: Start > Remote > SymbOS matches native guest pixels');
  await home();await chooseRemote(2);
  }
  async function waitRemoteText(wanted){
   const deadline=Date.now()+30000;let lines;
   while(Date.now()<deadline){
    await page.waitForTimeout(100);const s=await state();assert.equal(s.fault|s.recoveries,0);
    lines=Array.from({length:20},(_,row)=>Array.from({length:31},(_,col)=>{
     const x=col*8,y=row*8,bg=pixel(s,x,y),g=Array(5).fill(0);
     for(let gx=0;gx<5;gx++)for(let gy=0;gy<7;gy++)if(pixel(s,x+gx+1,y+gy)!==bg)g[gx]|=1<<gy;
     const c=font.findIndex(v=>v.every((v,j)=>v===g[j]));return c<0?'?':String.fromCharCode(c+32);
    }).join(''));
    if(lines.some(l=>l.includes(wanted))&&s.received===s.applied)return;
   }throw new Error('Missing remote text '+wanted+JSON.stringify(lines));
  }
  if(!radioOnly){
  await move(238,149);await waitRemoteText('WEB VIA RAW TEXT');console.log('PASS: Start > Remote > Lynx opens directly');
  assert.equal(text(await state(),8,3,4),'UNOS');
  const rect=()=>page.evaluate(()=>Array.from({length:4},(_,i)=>Module._web_read_sram(sym.win+i)));
  assert.deepEqual(await rect(),[2,3,27,14]);
  await page.screenshot({path:base+'/lynx.png'});
  async function dragTo(x,y,nx,ny){
   await move(x,y);await page.keyboard.down('s');await frames(4);await idle();
   await move(nx,ny);await frames(4);await idle();await page.keyboard.up('s');await frames(4);await idle();
  }
  await dragTo(222,132,182,108);assert.deepEqual(await rect(),[2,3,22,11]);await move(238,149);await waitRemoteText('WEB VIA RAW TEXT');
  await dragTo(50,27,74,35);assert.deepEqual(await rect(),[5,4,22,11]);await move(238,149);await waitRemoteText('WEB VIA RAW TEXT');
  await click(199,35);assert.deepEqual(await rect(),[0,2,31,16]);await move(238,149);await waitRemoteText('WEB VIA RAW TEXT');
  await page.screenshot({path:base+'/lynx-maximized.png'});
  await click(225,19);assert.deepEqual(await rect(),[5,4,22,11]);await move(238,149);await waitRemoteText('WEB VIA RAW TEXT');
  await start();await move(50,78);await press('Enter');await move(238,149);await waitRemoteText('WEB VIA RAW TEXT');
  assert.equal(text(await state(),8,3,4),'UNOS');
  await page.screenshot({path:base+'/lynx-resized.png'});
  await click(211,35);await idle();assert.equal(await byte('wanted'),0);
  console.log('PASS: native Lynx window move, resize, maximize/restore, Start overlay and close through real AVR/ESP/Room');
  }
  const radioStats=async()=> (await(await page.request.get(new URL('/test/radio',fixture.url).href)).json());
  const audio=()=>page.evaluate(()=>{
   const u32=a=>Array.from({length:4},(_,i)=>Module._web_read_sram(a+i)).reduce((n,v,i)=>n+v*2**(8*i),0);
   return {received:u32(sym.uos_radio_received),buffered:u32(sym.uos_radio_buffered),
    pcm:Array.from({length:524},(_,i)=>Module._web_read_sram(sym.mix_buf+i)),
    underruns:Module._web_read_sram(sym.uos_radio_underruns),mixerUnderruns:Module._web_read_sram(sym.uos_audio_underruns),
    drops:Module._web_read_sram(sym.uos_radio_drops)};
  });
  assert.equal((await radioStats()).audio_packets,0);
  const beforeAudio=await audio();
  await chooseRemote(3);await click(50,68);await move(238,149);
  await page.waitForFunction(()=>{
   const u32=a=>Array.from({length:4},(_,i)=>Module._web_read_sram(a+i)).reduce((n,v,i)=>n+v*2**(8*i),0);
   return u32(sym.uos_radio_received)>8000 && Array.from({length:524},(_,i)=>Module._web_read_sram(sym.mix_buf+i)).some(v=>v!==128);
  },null,{timeout:30000});
  await page.screenshot({path:base+'/radio-playing.png'});
  assert.ok((await audio()).pcm.some(v=>v<100));
  console.log('PASS: native Radio preset produced non-silent PCM in the real AVR mixer');
  await home();await chooseRemote(2);await move(238,149);await waitRemoteText('WEB VIA RAW TEXT');
  await page.waitForFunction(()=>Array.from({length:524},(_,i)=>Module._web_read_sram(sym.mix_buf+i)).some(v=>v!==128),null,{timeout:3000});
  assert.equal((await radioStats()).commands.filter(c=>c.startsWith('Hello ')).length,1,'App switch restarted Radio');
  console.log('PASS: background Radio survives a Lynx app handshake without reconnecting');
  if(!radioOnly){
  await home();await chooseRemote(0);await converge('geos128',640);
  await page.waitForFunction(()=>Array.from({length:524},(_,i)=>Module._web_read_sram(sym.mix_buf+i)).some(v=>v!==128),null,{timeout:3000});
  assert.equal((await radioStats()).commands.filter(c=>c.startsWith('Hello ')).length,1,'GEOS switch restarted Radio');
  }
  await home();await chooseRemote(3);await click(50,114);await move(238,149);await frames(10);
  assert.ok((await audio()).pcm.every(v=>v===128));
  await page.waitForTimeout(400);const paused=(await radioStats()).audio_packets;await page.waitForTimeout(1200);
  assert.equal((await radioStats()).audio_packets,paused,'Paused Radio sent audio');
  await page.screenshot({path:base+'/radio-paused.png'});
  await click(50,114);await move(238,149);
  await page.waitForFunction(()=>Array.from({length:524},(_,i)=>Module._web_read_sram(sym.mix_buf+i)).some(v=>v!==128),null,{timeout:30000});
  await click(110,114);await move(238,149);await frames(10);
  assert.ok((await audio()).pcm.every(v=>v===128));
  await page.waitForTimeout(400);const stopped=(await radioStats()).audio_packets;await page.waitForTimeout(1200);
  assert.equal((await radioStats()).audio_packets,stopped,'Stopped Radio sent audio');
  const radio=await radioStats(),afterAudio=await audio();
  assert.equal(afterAudio.drops,0,'Radio dropped PCM packets');
  assert.equal(afterAudio.underruns,0,'Radio exhausted its decoded PCM reserve');
  assert.equal(afterAudio.mixerUnderruns,beforeAudio.mixerUnderruns,'Radio missed an AVR mixer deadline');
  radio.audio={underruns:afterAudio.underruns,drops:afterAudio.drops,mixerUnderruns:afterAudio.mixerUnderruns,baselineMixerUnderruns:beforeAudio.mixerUnderruns};await home();
  console.log('PASS: real AVR Radio playback, native presets, background Lynx audio, pause/resume/stop, centered idle PCM and zero idle audio packets');
  await start();await click(50,66);await move(238,149);await waitRemoteText('UNOS / SERVER WORKSPACE');
  await click(8,12);await press('q');await press('w');
  await start();await click(50,114);await move(238,149);await waitRemoteText('Saved note001.txt');
  const files=await(await page.request.get(new URL('/test/native-files',fixture.url).href)).json();assert.equal(files['note001.txt'],'A');
  await home();await page.screenshot({path:base+'/native-desktop.png'});
  const final=await state();assert.equal(final.fault|final.recoveries,0);assert.deepEqual(errors,[]);
  fs.writeFileSync(base+(radioOnly?'/browser-radio-result.json':'/browser-result.json'),JSON.stringify({radioOnly,offlineDesktop:true,backgroundConnect:true,startRemote:radioOnly?['Lynx','Radio']:['GEOS','SymbOS','Lynx','Radio'],lynxWindow:!radioOnly,radio,menuSaveUnder:true,files,uartFaults:final.fault,recoveries:final.recoveries},null,2));
  console.log('PASS: native desktop, background connection, all Remote apps, file/editor save via Start, zero UART/SPI faults');
 }catch(e){console.log(await page.evaluate(()=>Object.fromEntries(['state','backend','job','wanted','menu','submenu','uos_uart_faults','uos_stream_error'].map(n=>[n,Module._web_read_sram(sym[n])]))).catch(()=>({})));await page.screenshot({path:base+'/browser-failed.png'}).catch(()=>{});throw e;}
 finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
