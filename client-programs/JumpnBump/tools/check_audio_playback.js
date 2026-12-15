const {chromium}=require('playwright'),fs=require('fs'),path=require('path'),assert=require('assert');
const visibility=require('./frame_visibility');
const root=path.resolve(__dirname,'..'),sym={};
for(const line of fs.readFileSync(path.join(root,'tests/build/release-symbols.txt'),'utf8').split('\n')){const a=line.trim().split(/\s+/);if(a.length===3)sym[a[2]]=parseInt(a[0],16)&65535;}
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--autoplay-policy=no-user-gesture-required','--disable-background-timer-throttling']});
 const results=[];
 try{for(const banks of [64,2,32]){
 const p=await browser.newPage();
 await p.goto('https://uzenet.us/try/');await p.waitForFunction(()=>Module.ready);
 const buffer=fs.readFileSync(path.join(root,'default/JUMPNBMP.UZE'));buffer[0x199]=banks;
 await p.locator('#rom').setInputFiles({name:'JUMPNBMP.UZE',mimeType:'application/octet-stream',buffer});
 await p.evaluate(s=>{window.sym=s;window.read=n=>Module._web_read_sram(sym[n]);},sym);
 await p.waitForFunction(()=>read('jnb_audio_loaded')===1,null,{timeout:45000});
 await p.locator('canvas').click();
 await p.evaluate(()=>{
  const start=sym.jnb_audio_ring&4095,sram=Array.from({length:4096},(_,i)=>Module._web_read_sram(i)),match=sram.slice(start,start+16);
  // A silent SFX-only ring is all 128. Compare the full SRAM image to
  // distinguish CPU state from equally silent audio buffers in the heap.
  const hits=[];for(let k=start;k<HEAPU8.length-7000;k++){if(match.every((v,i)=>HEAPU8[k+i]===v) && sram.every((v,i)=>HEAPU8[k-start+i]===v))hits.push(k-start);}
  if(hits.length!==1)throw Error('CPU SRAM identification ambiguous '+hits.length);
  window.cpuBase=hits[0];window.io=n=>HEAPU8[cpuBase+6144+n];
 });
 await p.evaluate(()=>{const node=Module.SDL2.audio.scriptProcessorNode,old=node.onaudioprocess;window.audioStats={count:0,min:1,max:-1,squares:0,blocks:0};node.onaudioprocess=e=>{old(e);const x=e.outputBuffer.getChannelData(0),s=audioStats;s.blocks++;for(const v of x){s.count++;s.min=Math.min(s.min,v);s.max=Math.max(s.max,v);s.squares+=v*v;}};});
 await p.waitForTimeout(3000);
 const title=await p.evaluate(()=>({banks:read('jnb_ram_banks'),music:read('jnb_music_available'),underruns:read('jnb_audio_underruns'),audio:{...audioStats}}));
 assert.equal(title.banks,banks);assert.equal(title.music,banks>=32?1:0);
 await p.screenshot({path:path.join(root,`tests/build/audio-title-${banks}.png`)});
 await p.keyboard.press('Enter',{delay:250});
 await p.waitForFunction(()=>read('jnb_un_stage')===3);
 await p.keyboard.down('ArrowRight');await p.keyboard.down('ArrowUp');
 const samples=[];
 for(let i=0;i<20;i++){await p.waitForTimeout(100);samples.push(await p.evaluate(()=>({underruns:read('jnb_audio_underruns'),frame:read('jnb_frame_counter'),wr:read('jnb_audio_write'),rd:io(0x3e),dac:io(0xb3),acc:io(0x4a),state:read('jnb_audio_decode_state')})));}
 const video=await visibility(p,path.join(root,`tests/build/audio-visible-${banks}.png`));
 if(video.visible<Math.ceil(video.total/3)){
  await p.screenshot({path:path.join(root,`tests/build/audio-failed-${banks}.png`)});
  console.log('FAILED_VIDEO',await p.evaluate(()=>({stage:read('jnb_un_stage'),ready:read('rcproam_vm_ready'),loading:read('m18_loading_raster'),lines:read('render_lines_count'),base:Array.from({length:4},(_,i)=>Module._web_read_sram(sym.rcproam_vm+i))})));
 }
 assert(video.visible>=Math.ceil(video.total/3),'Gameplay rendered too few visible frames: '+JSON.stringify(video));
 samples.push(await p.evaluate(()=>({underruns:read('jnb_audio_underruns'),frame:read('jnb_frame_counter')})));
 await p.keyboard.up('ArrowUp');await p.keyboard.up('ArrowRight');
 const play=await p.evaluate(()=>({stage:read('jnb_un_stage'),audio:{...audioStats},sp:io(0x5d)+(io(0x5e)<<8)}));
 assert.equal(new Set(samples.map(s=>s.underruns)).size,1,'Playback underrun during steady gameplay');
 assert(play.audio.max-play.audio.min>0.1,'No decoded sound output');
 results.push({banks,title,play,samples,video});console.log(JSON.stringify({banks,title,play,samples,video}));
 await p.screenshot({path:path.join(root,`tests/build/audio-playing-${banks}.png`)});await p.close();
 }
 fs.writeFileSync(path.join(root,'tests/build/audio-playback.json'),JSON.stringify({passed:true,rom_sha256:require('crypto').createHash('sha256').update(fs.readFileSync(path.join(root,'default/JUMPNBMP.UZE'))).digest('hex'),rate:15180,results},null,2));
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
