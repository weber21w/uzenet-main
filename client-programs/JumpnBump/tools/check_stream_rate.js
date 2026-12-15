/* Real AVR + candidate local firmware + public authenticated Room. Candidate
 * JS/WASM is intercepted in these private contexts; production is not changed. */
const {chromium}=require('playwright'),fs=require('fs'),path=require('path'),assert=require('assert');
const visibility=require('./frame_visibility');
const root=path.resolve(__dirname,'..'),out=path.join(root,'tests/build'),sym={};
for(const l of fs.readFileSync(path.join(out,'release-symbols.txt'),'utf8').split('\n')){
 const a=l.trim().split(/\s+/);if(a.length===3)sym[a[2]]=parseInt(a[0],16)&65535;
}
const rom=fs.readFileSync(path.join(root,'default/JUMPNBMP.UZE'));
const build=path.join(out,'stream-browser-source/_obj_/emscripten');
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio','--disable-background-timer-throttling','--disable-renderer-backgrounding','--disable-backgrounding-occluded-windows']});
 const pages=[];
 const state=p=>p.evaluate(()=>{
  const word=a=>Module._web_read_sram(a)|(Module._web_read_sram(a+1)<<8);
  return {stage:read('jnb_un_stage'),error:read('jnb_un_error'),mask:read('jnb_un_network_mask'),local:read('jnb_un_local_mask'),fields:Module._main_web_frame_count(),captures:word(sym.jnb_net_tx_frames),updates:Array.from({length:4},(_,i)=>word(sym.jnb_net_rx_updates+2*i)),frame:read('jnb_frame_counter'),audio_underruns:read('jnb_audio_underruns'),diagnostics:typeof Module._web_net_jnb_diagnostics==='function'?Array.from({length:40},(_,i)=>Module._web_net_jnb_diagnostics(i)):[],status:document.querySelector('#networkStatus').textContent};
 });
 async function boot(){
  const ctx=await browser.newContext(),p=await ctx.newPage();pages.push(p);
  await p.route(/\/cuzebox[^/]*\.js(?:\?.*)?$/,r=>r.fulfill({path:path.join(build,'cuzebox.js'),contentType:'application/javascript'}));
  await p.route(/\/cuzebox[^/]*\.wasm(?:\?.*)?$/,r=>r.fulfill({path:path.join(build,'cuzebox.wasm'),contentType:'application/wasm'}));
  p.on('pageerror',e=>console.log('PAGE ERROR',String(e)));
  await p.goto('https://uzenet.us/try/');await p.waitForFunction(()=>Module.ready);
  await p.evaluate(s=>{window.sym=s;window.read=n=>Module._web_read_sram(sym[n]);},sym);
  await p.locator('#rom').setInputFiles({name:'JUMPNBMP.UZE',mimeType:'application/octet-stream',buffer:rom});
  await p.waitForFunction(()=>read('jnb_un_stage')===5,null,{timeout:45000});
  await p.locator('#guest').click();
  await p.waitForFunction(()=>/Connected|Online/.test(document.querySelector('#networkStatus').textContent),null,{timeout:30000});
  await p.locator('canvas').focus();await p.keyboard.press('ArrowDown',{delay:100});await p.keyboard.press('Enter',{delay:150});return p;
 }
 try{
  const host=await boot();await host.waitForFunction(()=>read('jnb_un_stage')===1,null,{timeout:30000});
  await host.keyboard.press('Enter',{delay:150});await host.waitForFunction(()=>read('jnb_un_stage')===3,null,{timeout:30000});
  const client=await boot();
  for(const p of pages)await p.waitForFunction(()=>read('jnb_un_stage')===3 && read('jnb_un_network_mask')===3,null,{timeout:45000});
  await client.keyboard.down('ArrowRight');
  await host.waitForFunction(()=>Boolean(Module._web_read_sram(sym.player+14+8)&128),null,{timeout:15000});
  await client.keyboard.up('ArrowRight');await host.waitForTimeout(2000);
  const before=await Promise.all(pages.map(state)),start=Date.now();
  await host.waitForTimeout(Number(process.env.JNB_RATE_MS||15000));
  const after=await Promise.all(pages.map(state)),seconds=(Date.now()-start)/1000;
  const fields=after[0].fields-before[0].fields,captures=(after[0].captures-before[0].captures)&65535;
  const updates=after[1].updates.map((v,i)=>(v-before[1].updates[i])&65535);
  const result={rom_sha256:require('crypto').createHash('sha256').update(rom).digest('hex'),seconds,host_fields_hz:fields/seconds,host_captures_hz:captures/seconds,client_updates_hz:updates.map(n=>n/seconds),captures_per_host_field:captures/fields,updates_per_host_field:updates.map(n=>n/fields),before,after};
  result.video=await Promise.all(pages.map((p,i)=>visibility(p,path.join(out,`stream-visible-${i}.png`))));
  fs.writeFileSync(path.join(out,'stream-rate.json'),JSON.stringify(result,null,2));console.log(JSON.stringify(result,null,2));
  assert(after.every(s=>s.stage===3),'Link failed');
  assert(captures/fields>=.95,'Host simulation is not running once per field');
  assert(updates.every(n=>n/fields>=.9),'Client did not receive every rabbit near field rate');
  assert(result.client_updates_hz.every(hz=>hz>=55),'Wall-clock delivery is below 55 Hz');
 }finally{
  for(const p of pages)console.log('FINAL',await state(p).catch(e=>({error:String(e)})));
  await browser.close();
 }
})().catch(e=>{console.error(e);process.exitCode=1;});
