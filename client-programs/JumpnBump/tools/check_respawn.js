/* Real AVR browser test: a death/respawn must blink, then become solid. */
const {chromium}=require('playwright'),fs=require('fs'),path=require('path'),assert=require('assert');
const root=path.resolve(__dirname,'..'),sym={};
for(const line of fs.readFileSync(path.join(root,'tests/build/release-symbols.txt'),'utf8').split('\n')){
 const a=line.trim().split(/\s+/);if(a.length===3)sym[a[2]]=parseInt(a[0],16)&65535;
}
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio','--disable-background-timer-throttling']});
 try{
  const p=await browser.newPage();await p.goto('https://uzenet.us/try/');await p.waitForFunction(()=>Module.ready);
  const source=fs.readFileSync(path.join(root,'default/JUMPNBMP.UZE')),buffer=Buffer.from(source);buffer[0x199]=2;
  await p.locator('#rom').setInputFiles({name:'JUMPNBMP.UZE',mimeType:'application/octet-stream',buffer});
  await p.evaluate(s=>{window.sym=s;window.read=n=>Module._web_read_sram(sym[n]);},sym);
  await p.waitForFunction(()=>read('jnb_audio_loaded')===1 && read('jnb_un_stage')===5,null,{timeout:45000});
  const memory=await p.evaluate(()=>({banks:read('jnb_ram_banks'),music:read('jnb_music_available')}));
  assert.equal(memory.banks,2,'Respawn fixture must use the minimum 128 KiB SPI RAM');
  assert.equal(memory.music,0,'Minimum RAM must select SFX-only playback');
  await p.locator('canvas').focus();await p.keyboard.press('Enter',{delay:200});
  await p.waitForFunction(()=>read('jnb_un_stage')===3);
  await p.evaluate(()=>{
   const start=sym.jnb_audio_ring&4095,match=Array.from({length:16},(_,i)=>Module._web_read_sram(start+i)),hits=[];
   for(let k=start;k<HEAPU8.length-7000;k++)if(match.every((v,i)=>HEAPU8[k+i]===v) && [0x100,0x180,0x200,0xfdd].every(a=>HEAPU8[k-start+a]===Module._web_read_sram(a)))hits.push(k-start);
   /* The audio ring may be silent and match several zero-filled heap areas.
      Identify the complete SRAM contents before allowing any fixture write. */
   const ram=Array.from({length:4096},(_,a)=>Module._web_read_sram(a));
   const exact=hits.filter(base=>ram.every((v,a)=>a<0x100||HEAPU8[base+a]===v));
   if(exact.length!==1)throw Error('CPU SRAM identification ambiguous '+exact.length+' full / '+hits.length+' partial');
   window.cpuBase=exact[0];window.poke=(a,v)=>HEAPU8[cpuBase+(a&4095)]=v;
   poke(sym.player_enabled,1); /* Isolate one rabbit from bot attacks. */
   poke(sym.player+9,4);poke(sym.player+10,1); /* One tick left before respawn. */
  });
  await p.waitForFunction(()=>Boolean(Module._web_read_sram(sym.player+9)&128));
  const samples=[];let expired=false;
  for(let i=0;i<800;i++){
   await p.waitForTimeout(10);
   const s=await p.evaluate(()=>({state:Module._web_read_sram(sym.player+9),timer:Module._web_read_sram(sym.player+10),width:Module._web_read_sram(sym.jnb_m18_sprites+4),frame:read('jnb_frame_counter')}));
   samples.push(s);if(!(s.state&128)){expired=true;break;}
  }
  const active=samples.filter(s=>s.state&128);
  assert(active.length>10 && active.some(s=>s.width===0) && active.some(s=>s.width===16),'Protected rabbit did not blink');
  let transitions=0;for(let i=1;i<active.length;i++)transitions+=active[i].width!==active[i-1].width;
  assert(transitions>=8,'Blink was too slow: '+transitions);assert(expired,'Protection never expired');
  await p.waitForFunction(()=>Module._web_read_sram(sym.jnb_m18_sprites+4)===16);
  assert.equal(await p.evaluate(()=>Module._web_read_sram(sym.player+10)),0);
  const result={passed:true,rom_sha256:require('crypto').createHash('sha256').update(source).digest('hex'),memory,transitions,samples};
  fs.writeFileSync(path.join(root,'tests/build/respawn-browser.json'),JSON.stringify(result,null,2));
  await p.screenshot({path:path.join(root,'tests/build/respawn-expired.png')});
  console.log('PASS real AVR respawn: protection, rapid blink, expiry; transitions',transitions);
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
