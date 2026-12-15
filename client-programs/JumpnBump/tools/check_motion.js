/* Run the production AVR horizontal path with real browser controller input. */
const {chromium}=require('playwright'),fs=require('fs'),path=require('path'),assert=require('assert');
const visibility=require('./frame_visibility');
const root=path.resolve(__dirname,'..'),out=path.join(root,'tests/build'),sym={};
for(const l of fs.readFileSync(path.join(out,'release-symbols.txt'),'utf8').split('\n')){
 const a=l.trim().split(/\s+/);if(a.length===3)sym[a[2]]=parseInt(a[0],16)&65535;
}
const buffer=fs.readFileSync(path.join(root,'default/JUMPNBMP.UZE'));
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio','--disable-background-timer-throttling']});
 try{
  const p=await browser.newPage();await p.goto('https://uzenet.us/try/');await p.waitForFunction(()=>Module.ready);
  await p.evaluate(s=>{window.sym=s;window.read=n=>Module._web_read_sram(sym[n]);},sym);
  await p.locator('#rom').setInputFiles({name:'JUMPNBMP.UZE',mimeType:'application/octet-stream',buffer});
  await p.waitForFunction(()=>read('jnb_un_stage')===5,null,{timeout:45000});
  await p.locator('canvas').focus();await p.keyboard.press('Enter',{delay:150});
  await p.waitForFunction(()=>read('jnb_un_stage')===3 && read('jnb_frame_counter')>10);
  const samples=[];
  for(const [keys,mask] of [[['ArrowRight'],128],[['ArrowLeft'],64],[['ArrowLeft','ArrowRight'],192],[['a'],1],[[],0]]){
   for(const key of keys)await p.keyboard.down(key);
   await p.waitForFunction(m=>(Module._web_read_sram(sym.player+8)&193)===m,mask);
   if(mask===128 || mask===64)await p.waitForFunction(m=>{
    let v=Module._web_read_sram(sym.player+4)|(Module._web_read_sram(sym.player+5)<<8);
    if(v>32767)v-=65536;
    return m===128?v>0:v<0;
   },mask);
   const before=await p.evaluate(()=>read('jnb_frame_counter'));
   await p.waitForTimeout(900);
   const sample=await p.evaluate(()=>{
    const word=a=>{let v=Module._web_read_sram(a)|(Module._web_read_sram(a+1)<<8);return v>32767?v-65536:v;};
    return {stage:read('jnb_un_stage'),frame:read('jnb_frame_counter'),players:Array.from({length:4},(_,i)=>({x:word(sym.player+i*14),y:word(sym.player+i*14+2)}))};
   });
   assert.equal(sample.stage,3);assert.notEqual(sample.frame,before);
   assert(sample.players.every(q=>q.x>=0 && q.x<=21567 && q.y<=17408));
   samples.push({keys,...sample});
   for(const key of keys)await p.keyboard.up(key);
  }
  const video=await visibility(p,path.join(out,'motion-visible.png'));
  assert(video.visible>=5,'Too few visible gameplay fields');
  fs.writeFileSync(path.join(out,'motion-browser.json'),JSON.stringify({passed:true,rom_sha256:require('crypto').createHash('sha256').update(buffer).digest('hex'),samples,video},null,2));
  console.log('PASS horizontal controls, simultaneous directions, B input, world bounds and visible gameplay',video);
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
