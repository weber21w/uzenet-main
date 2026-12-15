/* Repository integration test: real AVR, embedded endpoint and guest Room. */
const {chromium}=require('playwright');
const visibility=require('./frame_visibility');
const fs=require('fs'),path=require('path'),assert=require('assert');
const root=path.resolve(__dirname,'..'),out=path.join(root,'tests/build'),sym={};
for(const line of fs.readFileSync(process.env.JNB_SYMBOLS || path.join(out,'release-symbols.txt'),'utf8').split('\n')){
 const v=line.trim().split(/\s+/);if(v.length===3)sym[v[2]]=parseInt(v[0],16)&65535;
}
const romBuffer=fs.readFileSync(process.env.JNB_ROM || path.join(root,'default/JUMPNBMP.UZE'));
const romSHA=require('crypto').createHash('sha256').update(romBuffer).digest('hex');
fs.writeFileSync(path.join(out,process.env.JNB_PUBLIC?'live-public.json':'live-release.json'),JSON.stringify({passed:false,rom_sha256:romSHA}));
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio','--disable-background-timer-throttling','--disable-renderer-backgrounding','--disable-backgrounding-occluded-windows']});
 const pages=[],errors=[];
 const state=p=>p.evaluate(()=>({stage:read('jnb_un_stage'),error:sym.jnb_un_error?read('jnb_un_error'):null,mask:read('jnb_un_network_mask'),local:read('jnb_un_local_mask'),bots:read('bot_enabled'),frame:read('jnb_frame_counter'),ram:sym.jnb_ram_banks?read('jnb_ram_banks'):null,asset_error:sym.jnb_asset_error?read('jnb_asset_error'):null,music:sym.jnb_music_available?read('jnb_music_available'):null,audio:sym.jnb_audio_loaded?read('jnb_audio_loaded'):null,uart:Module._web_uart_diagnostic(),status:document.querySelector('#networkStatus').textContent,players:Array.from({length:4},(_,i)=>{const b=sym.player+i*14,word=a=>{const v=Module._web_read_sram(a)|(Module._web_read_sram(a+1)<<8);return v>32767?v-65536:v;};return {x:word(b),y:word(b+2),state:Module._web_read_sram(b+9),timer:Module._web_read_sram(b+10),anim:Module._web_read_sram(b+12)};})}));
 async function boot(retry=false,local=false){
  const context=await browser.newContext(),p=await context.newPage();pages.push(p);
  p.on('pageerror',e=>errors.push(String(e)));
  await p.goto(process.env.JNB_URL || (process.env.JNB_PUBLIC ? 'https://uzenet.us/try/' : 'https://uzenet.us/try/jumpnbump-candidate.html'));await p.waitForFunction(()=>Module.ready);
  await p.evaluate(s=>{window.sym=s;window.read=n=>Module._web_read_sram(sym[n]);},sym);
  if(process.env.JNB_PUBLIC){
   const select=p.getByRole('combobox');
   await p.waitForFunction(()=>Array.from(document.querySelectorAll('option')).some(o=>o.textContent.includes("Jump'n Bump")));
   const value=await select.locator('option').evaluateAll(opts=>opts.find(o=>o.textContent.includes("Jump'n Bump")).value);
   await select.selectOption(value);await p.getByRole('button',{name:'Load selected game',exact:true}).click();
   await p.waitForTimeout(1000);
  }else await p.locator('#rom').setInputFiles({name:'JUMPNBMP.UZE',mimeType:'application/octet-stream',buffer:romBuffer});
  await p.waitForFunction(()=>read('jnb_un_stage')===5,null,{timeout:45000});
  await p.waitForTimeout(6000); /* User can take time to connect after loading. */
  assert.equal((await state(p)).stage,5);
  await p.screenshot({path:path.join(out,'live-title.png')});
  await p.locator('canvas').focus();
  if(local){
   await p.keyboard.press('Enter',{delay:250});
   await p.waitForFunction(()=>read('jnb_un_stage')===3 && read('jnb_frame_counter')>10);
   await p.keyboard.down('ArrowRight');
   await p.waitForFunction(()=>Boolean(Module._web_read_sram(sym.player+8)&128));
   await p.keyboard.up('ArrowRight');
   await p.keyboard.down('a'); /* Default CUzeBox SNES B mapping. */
   await p.waitForFunction(()=>Boolean(Module._web_read_sram(sym.player+8)&1));
   await p.keyboard.up('a');
   await context.close();pages.pop();return;
  }
  await p.keyboard.press('ArrowDown',{delay:100});
  await p.waitForFunction(()=>read('jnb_un_stage')===6);
  if(retry){
   await p.keyboard.press('Enter',{delay:250});
   await p.waitForFunction(()=>read('jnb_un_stage')===4,null,{timeout:15000});
   await p.screenshot({path:path.join(out,'live-retry.png')});
  }
  await p.locator('#guest').click();
  await p.waitForFunction(()=>/Connected|Online/.test(document.querySelector('#networkStatus').textContent),null,{timeout:30000});
  await p.locator('canvas').focus();await p.keyboard.press('Enter',{delay:250});
  console.log('CONNECTED',await state(p));return p;
 }
 try{
  if(!process.env.JNB_SOAK && !process.env.JNB_SMOKE)await boot(false,true);
  const host=await boot(!process.env.JNB_SOAK && !process.env.JNB_SMOKE);
  await host.waitForFunction(()=>read('jnb_un_stage')===1,null,{timeout:30000});
  await host.screenshot({path:path.join(out,'live-waiting.png')});
  await host.locator('canvas').focus();await host.keyboard.press('Enter',{delay:250});
  await host.waitForFunction(()=>read('jnb_un_stage')===3,null,{timeout:30000});
  assert.equal((await state(host)).mask,1);
  await host.waitForTimeout(3000);
  const late=await boot();
  for(const p of pages)await p.waitForFunction(()=>read('jnb_un_stage')===3 && read('jnb_un_network_mask')===3,null,{timeout:45000});
  await late.locator('canvas').focus();await late.keyboard.down('ArrowRight');await host.waitForFunction(()=>Boolean(Module._web_read_sram(sym.player+14+8)&128),null,{timeout:20000});await late.waitForTimeout(2000);await late.keyboard.up('ArrowRight');
  await late.keyboard.down('a');
  await host.waitForFunction(()=>Boolean(Module._web_read_sram(sym.player+14+8)&16),null,{timeout:20000});
  await late.keyboard.up('a');
  if(process.env.JNB_SOAK){
   for(const p of pages)await p.evaluate(()=>{
    window.movementSamples={changes:0,position_changes:0,last_position:'',last:read('jnb_frame_counter'),started:performance.now()};
    window.movementTimer=setInterval(()=>{
     const current=read('jnb_frame_counter');
     if(current!==movementSamples.last)movementSamples.changes++;
     movementSamples.last=current;
     const position=Array.from({length:4},(_,i)=>Array.from({length:4},(_,j)=>Module._web_read_sram(sym.player+i*14+j)).join(',')).join(';');
     if(movementSamples.last_position && position!==movementSamples.last_position)movementSamples.position_changes++;
     movementSamples.last_position=position;
    },16);
   });
   const samples=[];
   const seconds=Math.max(180,Number(process.env.JNB_SOAK)||0);
   for(let i=0;i<seconds;i++){
    const states=await Promise.all(pages.map(state));
    samples.push({seconds:i,states});
    if(i%10===0 || states.some(s=>s.stage===4))console.log('SOAK',JSON.stringify(samples[samples.length-1]));
    if(states.some(s=>s.stage===4))break;
    await host.waitForTimeout(1000);
   }
   const movement=await Promise.all(pages.map(p=>p.evaluate(()=>{
    clearInterval(movementTimer);
    return {...movementSamples,seconds:(performance.now()-movementSamples.started)/1000};
   })));
   console.log('MOVEMENT',movement);
   fs.writeFileSync(path.join(out,'network-soak.json'),JSON.stringify({rom_sha256:romSHA,movement,samples},null,2));
   assert(samples.every(s=>s.states.every(p=>p.stage===3)),'Connection failed during soak');
   assert(movement[1].position_changes>movement[1].changes*2,'Remote movement did not advance between snapshots');
  }
  const video=[];
  for(let i=0;i<pages.length;i++){
   const v=await visibility(pages[i],path.join(out,`live-visible-${i}.png`));video.push(v);
   assert(v.visible>=Math.ceil(v.total/3),'Online gameplay rendered too few frames: '+JSON.stringify(v));
  }
  const states=await Promise.all(pages.map(state));assert(states.every(s=>s.stage===3),'Both clients must remain in gameplay');assert.equal(states[0].bots,12);assert.equal(states[1].local,2);assert.deepEqual(errors,[]);
  for(let i=0;i<pages.length;i++)await pages[i].screenshot({path:path.join(out,`live-playing-${i}.png`)});
  fs.writeFileSync(path.join(out,process.env.JNB_PUBLIC?'live-public.json':'live-release.json'),JSON.stringify({passed:true,rom_sha256:romSHA,server:'uzenet.us',title:true,delayed_connect:true,local:!process.env.JNB_SOAK && !process.env.JNB_SMOKE,retry:!process.env.JNB_SOAK && !process.env.JNB_SMOKE,solo_start:true,late_join:true,physical_button_mapping:true,button_b:true,video,states,errors},null,2));
  console.log('PASS',states);
 }finally{
  for(let i=0;i<pages.length;i++){
   console.log('FINAL',i,await state(pages[i]).catch(()=>({})));
   if(await pages[i].evaluate(()=>read('jnb_un_stage')===4).catch(()=>false)){
    const music=Array.from(fs.readFileSync(path.join(root,'data/audio/music-jump.wav')).subarray(44+4096,44+4096+48));
    const sfx=Array.from(fs.readFileSync(path.join(root,'data/audio/sfx-jump.wav')).subarray(44+512,44+512+32));
    console.log('FAILED_SNAPSHOT',await pages[i].evaluate(({music,sfx})=>{
     const offset=0x16000+4096,hits=[];
     for(let k=offset;k<HEAPU8.length-128;k++)if(music.every((v,j)=>HEAPU8[k+j]===v)){
      const base=k-offset;
      if(sfx.every((v,j)=>HEAPU8[base+0x7000+512+j]===v))hits.push(base);
     }
     if(hits.length!==1)return {hits};
     const base=hits[0],world=Array.from(HEAPU8.subarray(base+0xd000+67,base+0xd000+103));
     const players=Array.from({length:4},(_,j)=>{
      const a=4+j*8,u16=i=>world[i]|(world[i+1]<<8),s16=i=>{const v=u16(i);return v>32767?v-65536:v;};
      return {x:s16(a),y:s16(a+2),score:world[a+4],state:world[a+5],anim:world[a+6],tick:world[a+7]};
     });
     return {world,players};
    },{music,sfx}));
   }
   await pages[i].screenshot({path:path.join(out,`live-final-${i}.png`)}).catch(()=>{});
  }
  await browser.close();
 }
})().catch(e=>{console.error(e);process.exitCode=1;});

