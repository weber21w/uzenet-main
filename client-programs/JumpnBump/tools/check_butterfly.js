/* Real browser AVR: an original animated butterfly appears in local gameplay. */
const {chromium}=require('playwright'),fs=require('fs'),path=require('path'),assert=require('assert'),crypto=require('crypto');
const root=path.resolve(__dirname,'..'),out=path.join(root,'tests/build'),sym={};
const artifact=process.env.JNB_BROWSER_PREFIX||'butterfly59-browser';
for(const l of fs.readFileSync(path.join(out,'release-symbols.txt'),'utf8').split('\n')){const a=l.trim().split(/\s+/);if(a.length===3)sym[a[2]]=parseInt(a[0],16)&65535;}
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio','--disable-background-timer-throttling']});
 try{
  const p=await browser.newPage();await p.goto('https://uzenet.us/try/');await p.waitForFunction(()=>Module.ready);
  const buffer=fs.readFileSync(path.join(root,'default/JUMPNBMP.UZE'));
  await p.locator('#rom').setInputFiles({name:'JUMPNBMP.UZE',mimeType:'application/octet-stream',buffer});
  await p.evaluate(s=>{window.sym=s;window.read=n=>Module._web_read_sram(sym[n]);},sym);
  await p.waitForFunction(()=>read('jnb_un_stage')===5 && read('jnb_audio_loaded')===1,null,{timeout:45000});
  await p.locator('canvas').focus();await p.keyboard.press('Enter',{delay:200});
  await p.waitForFunction(()=>read('jnb_un_stage')===3);
  await p.evaluate(()=>{
   const ram=Array.from({length:4096},(_,a)=>Module._web_read_sram(a)),start=sym.player&4095,hits=[];
   for(let k=start;k<HEAPU8.length-7000;k++)if(ram.slice(start,start+16).every((v,i)=>HEAPU8[k+i]===v) && ram.every((v,a)=>a<256||HEAPU8[k-start+a]===v))hits.push(k-start);
   if(hits.length!==1)throw Error('CPU SRAM identification ambiguous '+hits.length);
   const poke=(a,v)=>HEAPU8[hits[0]+(a&4095)]=v;
   const word=(a,v)=>{poke(a,v);poke(a+1,v>>8);};
   poke(sym.player_enabled,1);poke(sym.bot_enabled,0);
   word(sym.player,160*64);word(sym.player+2,192*64);word(sym.player+4,0);word(sym.player+6,0);
   poke(sym.player+9,0);poke(sym.player+10,0);
  });
  await p.waitForFunction(()=>read('jnb_butterfly_drawn')===1,null,{timeout:15000});
  const samples=[];
  for(let i=0;i<40;i++){
   samples.push(await p.evaluate(()=>({drawn:read('jnb_butterfly_drawn'),frame:read('jnb_frame_counter'),tiles:read('rcproam_vm_ram_tile_used'),overflow:read('m18_sprite_overflow'),stage:read('jnb_un_stage')})));
   await p.waitForTimeout(50);
  }
  assert(samples.every(s=>s.stage===3 && !s.overflow));
  assert(samples.filter(s=>s.drawn).length>=10);
  assert(new Set(samples.filter(s=>s.drawn).map(s=>s.frame)).size>=4);
  await p.locator('canvas').screenshot({path:path.join(out,artifact+'.png')});
  fs.writeFileSync(path.join(out,artifact+'.json'),JSON.stringify({passed:true,rom_sha256:crypto.createHash('sha256').update(buffer).digest('hex'),fixture:'One local rabbit; other slots hidden to expose optional decoration. Original game code and browser AVR, no renderer patch.',samples},null,2));
  console.log('PASS animated butterfly in real browser gameplay; no overflow');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
