/* Run the AVR input/rollback fixture in the deployed browser emulator. */
const {chromium}=require('playwright');
const fs=require('fs'),path=require('path'),assert=require('assert'),crypto=require('crypto');
const root=path.resolve(__dirname,'..'),sym={};
for(const line of fs.readFileSync(path.join(root,'build/ROLLBACK.map'),'utf8').split('\n')){
 const m=line.match(/^\s+0x([0-9a-f]+)\s+(\w+)\s*$/i);if(m)sym[m[2]]=parseInt(m[1],16)&4095;
}
for(const name of ['test_phase','test_error','test_tiles','test_cache_checks','test_camera_checks','test_population_checks','test_stack_gap'])assert(Number.isInteger(sym[name]),'Missing symbol: '+name);
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio']});
 try{
  const p=await browser.newPage();
  if(process.env.CANDIDATE)await p.route(/\/cuzebox[^/]*\.(js|wasm)(\?.*)?$/,route=>{const n=/\.js(\?|$)/.test(route.request().url())?'cuzebox.js':'cuzebox.wasm';return route.fulfill({path:path.join(root,'build/web-candidate',n),contentType:n.endsWith('.js')?'application/javascript':'application/wasm'});});
  await p.goto('https://uzenet.us/try/');
  await p.waitForFunction(()=>Module.ready);await p.evaluate(s=>window.sym=s,sym);
  await p.locator('#rom').setInputFiles(path.join(root,'build/ROLLBACK.UZE'));
  await p.waitForFunction(()=>(Module._web_read_sram(sym.test_phase)===6&&Module._web_read_sram(sym.test_stack_gap)>0)||Module._web_read_sram(sym.test_error)!==0,null,{timeout:180000});
  const result=await p.evaluate(()=>Object.fromEntries(['test_phase','test_error','test_tiles','test_cache_checks','test_camera_checks','test_population_checks','test_stack_gap'].map(k=>[k,Module._web_read_sram(sym[k])+(k==='test_tiles'||k==='test_stack_gap'?256*Module._web_read_sram(sym[k]+1):0)])));
  result.rom_sha256=crypto.createHash('sha256').update(fs.readFileSync(path.join(root,'build/ROLLBACK.UZE'))).digest('hex');
  console.log(result);assert.equal(result.test_error,0);assert.equal(result.test_phase,6);
  assert.equal(result.test_cache_checks,24);assert.equal(result.test_camera_checks,1);assert.equal(result.test_population_checks,1);assert(result.test_stack_gap>=24);
  fs.writeFileSync(path.join(root,'build/browser-fixture.json'),JSON.stringify(result,null,2));
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
