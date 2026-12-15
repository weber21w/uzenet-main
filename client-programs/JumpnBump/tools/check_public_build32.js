/* Check the real catalog download, sources and unmodified public browser. */
const {chromium}=require('playwright'),fs=require('fs'),path=require('path'),assert=require('assert'),crypto=require('crypto');
const root=path.resolve(__dirname,'..'),out=path.join(root,'tests/build/release32');
const expected='25d2b00bfe0da99a98f60ac0e6803c5297fbd6af40044d9fac036a68f5d87e44';
const sym={};
for(const line of fs.readFileSync(path.join(root,'tests/build/release-symbols.txt'),'utf8').split('\n')){
 const a=line.trim().split(/\s+/);if(a.length===3)sym[a[2]]=parseInt(a[0],16)&65535;
}
(async()=>{
 const catalog=await (await fetch('https://uzenet.us/api/roms',{cache:'no-store'})).json();
 const game=catalog.roms.find(g=>g.id===25);assert(game && game.build===32 && game.sha256===expected);
 const response=await fetch('https://uzenet.us/api/roms/25/download',{cache:'no-store'});assert(response.ok);
 const bytes=Buffer.from(await response.arrayBuffer());assert.equal(crypto.createHash('sha256').update(bytes).digest('hex'),expected);
 assert.equal(bytes.length,1127424);
 const metadata=await (await fetch('https://uzenet.us/try/build.json',{cache:'no-store'})).json();
 assert.equal(metadata.active_browser,'cuzebox-jnb10.js');
 const manifest=JSON.parse(fs.readFileSync(path.join(out,'manifest.json')));
 for(const name of ['README.txt','source.tar.gz','browser-source.tar.gz','SHA256SUMS.txt']){
  const r=await fetch('https://uzenet.us/downloads/jumpnbump-32/'+name,{cache:'no-store'});assert(r.ok);
  assert.equal(crypto.createHash('sha256').update(Buffer.from(await r.arrayBuffer())).digest('hex'),manifest['downloads/'+name]);
 }
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio']});
 try{
  const p=await browser.newPage(),errors=[];p.on('pageerror',e=>errors.push(String(e)));
  await p.goto('https://uzenet.us/try/');await p.waitForFunction(()=>Module.ready);
  assert(await p.locator('script[src*="cuzebox-jnb10.js"]').count());
  await p.evaluate(s=>{window.sym=s;window.read=n=>Module._web_read_sram(sym[n]);},sym);
  await p.waitForFunction(()=>Array.from(document.querySelector('#gameLibrary').options).some(o=>o.value==='25'));
  await p.locator('#gameLibrary').selectOption('25');await p.locator('#loadGame').click();
  await p.waitForFunction(()=>read('jnb_un_stage')===5,null,{timeout:60000});
  await p.locator('canvas').focus();await p.keyboard.press('Enter',{delay:150});
  await p.waitForFunction(()=>read('jnb_un_stage')===3 && read('jnb_frame_counter')>15,null,{timeout:30000});
  assert.deepEqual(errors,[]);
  await p.screenshot({path:path.join(out,'public-playing.png')});
  const result={passed:true,build:32,rom_sha256:expected,catalog:true,download:true,sources:true,browser:metadata.active_browser,title:true,local:true,errors};
  fs.writeFileSync(path.join(out,'public-verified.json'),JSON.stringify(result,null,2));console.log(JSON.stringify(result));
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
