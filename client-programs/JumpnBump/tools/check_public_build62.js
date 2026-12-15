/* Load the published catalog cartridge through the ordinary browser UI. */
const {chromium}=require('playwright'),fs=require('fs'),path=require('path'),assert=require('assert'),crypto=require('crypto');
const root=path.resolve(__dirname,'..'),out=path.join(root,'tests/build'),sym={};
const expected='a2cbeec1558e242365d871e0d00b1dae1543d5b06e2d430c28d7d735cfa2ad74';
for(const line of fs.readFileSync(path.join(out,'release-symbols.txt'),'utf8').split('\n')){
 const a=line.trim().split(/\s+/);if(a.length===3)sym[a[2]]=parseInt(a[0],16)&65535;
}
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio','--disable-background-timer-throttling']});
 try{
  const p=await browser.newPage();await p.goto('https://uzenet.us/try/');await p.waitForFunction(()=>Module.ready);
  await p.evaluate(s=>{window.sym=s;window.read=n=>Module._web_read_sram(sym[n]);},sym);
  const select=p.getByRole('combobox');
  await p.waitForFunction(()=>Array.from(document.querySelectorAll('option')).some(o=>o.textContent.includes("Jump'n Bump")));
  const value=await select.locator('option').evaluateAll(opts=>opts.find(o=>o.textContent.includes("Jump'n Bump")).value);
  const response=p.waitForResponse(r=>new URL(r.url()).pathname==='/api/roms/25/download' && r.status()===200);
  await select.selectOption(value);await p.getByRole('button',{name:'Load selected game',exact:true}).click();
  const bytes=await (await response).body(),digest=crypto.createHash('sha256').update(bytes).digest('hex');assert.equal(digest,expected);
  const marker=bytes.indexOf(Buffer.from('UZROMID1JNBBOT01'));assert(marker>=512);assert.equal(bytes.readUInt32LE(marker+16),62);
  await p.waitForFunction(()=>read('jnb_un_stage')===5 && read('jnb_audio_loaded')===1,null,{timeout:45000});
  await p.locator('canvas').focus();await p.keyboard.press('Enter',{delay:200});
  await p.waitForFunction(()=>read('jnb_un_stage')===3);
  const start=await p.evaluate(()=>read('jnb_frame_counter'));await p.waitForTimeout(1000);
  const state=await p.evaluate(()=>({stage:read('jnb_un_stage'),frame:read('jnb_frame_counter'),overflow:read('m18_sprite_overflow')}));
  assert.equal(state.stage,3);assert.notEqual(state.frame,start);assert.equal(state.overflow,0);
  const report={passed:true,build:62,rom_sha256:digest,loaded_from_public_catalog:true,state};
  fs.writeFileSync(path.join(out,'release62/public-browser.json'),JSON.stringify(report,null,2));
  console.log('PASS published build 62: catalog download hash/identity, title, LOCAL start and advancing gameplay');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
