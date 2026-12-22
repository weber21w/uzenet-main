/* Isolated browser upload: save through AVR SD I/O, flush IDBFS, reload. */
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {chromium}=require(process.env.PLAYWRIGHT_MODULE||path.resolve(__dirname,'../../../build/browser-test-deps/node_modules/playwright'));
(async()=>{
 const [romPath,symbolPath,out]=process.argv.slice(2),symbols=JSON.parse(fs.readFileSync(symbolPath));
 const offsets=fs.readFileSync(path.resolve(__dirname,'../default/native/kernel/joust_asm_offsets.h'),'utf8');
 const scoreAddress=(symbols.ram+Number(offsets.match(/#define JO_P0Score (\d+)/)[1]))&4095;
 const image=fs.readFileSync(romPath),save=(61952+image.readUInt32LE(61964)+511)&~511;
 fs.mkdirSync(out,{recursive:true});
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio']});
 const page=await browser.newPage(),errors=[];page.on('pageerror',e=>errors.push(e.message));
 try{
  await page.goto(process.env.JOUST_WEB_URL||'https://uzenet.us/try/');
  await page.waitForFunction(()=>typeof Module!=='undefined'&&Module.ready,null,{timeout:60000});
  await page.locator('#rom').setInputFiles(path.resolve(romPath));
  const mode=async value=>page.waitForFunction(({address,value})=>Module._web_read_sram(address&4095)===value,{address:symbols.joust_frontend_mode,value},{timeout:90000});
  await page.waitForFunction(({a,b})=>Module._web_read_sram(a&4095)===1&&[4,5].includes(Module._web_read_sram(b&4095)),{a:symbols.joust_audio_enabled,b:symbols.joust_native_prepare_stage},{timeout:90000});
  const key=async name=>{await page.locator('#canvas').focus();await page.keyboard.down(name);await page.waitForTimeout(200);await page.keyboard.up(name);await page.waitForTimeout(200);};
  await key('Enter');await mode(2);
  // The public debug export reads SRAM. Locate its exact backing array for a
  // deterministic score fixture; verify all 4096 bytes before changing three.
  await page.evaluate(({scoreAddress})=>{
   const snapshot=Uint8Array.from({length:4096},(_,i)=>Module._web_read_sram(i));
   const probe=snapshot.slice(768,800),heap=HEAPU8;let found=-1;
   for(let i=heap.indexOf(probe[0]);i>=0;i=heap.indexOf(probe[0],i+1)){
    if(i<768||i-768+4096>heap.length)continue;
    if(!probe.every((v,n)=>heap[i+n]===v))continue;
    const base=i-768;if(!snapshot.every((v,n)=>heap[base+n]===v))continue;
    if(found>=0)throw Error('Ambiguous SRAM backing');found=base;
   }
   if(found<0)throw Error('SRAM backing not found');
   heap.set([0x12,0x34,0x56],found+scoreAddress);
  },{scoreAddress});
  await key('Tab');await mode(9);await key('Enter');await mode(6);
  const filename=path.basename(romPath);
  const saved=await page.evaluate(async({filename,save})=>{
   Module._main_web_save();await Module.flushStorage();
   const file=Module.FS.readFile('/user/roms/'+filename);
   return Array.from(file.slice(save+512+8,save+512+38));
  },{filename,save});
  assert.deepEqual(saved.slice(0,6),[0x12,0x34,0x56,23,23,23]);
  await page.screenshot({path:path.join(out,'saved-score.png')});
  await page.reload();await page.waitForFunction(()=>typeof Module!=='undefined'&&Module.ready,null,{timeout:60000});
  const restored=await page.evaluate(({filename,save})=>Array.from(Module.FS.readFile('/user/roms/'+filename).slice(save+512+8,save+512+38)),{filename,save});
  assert.deepEqual(restored,saved);assert.deepEqual(errors,[]);
  const result={avr_sd_write:true,browser_storage_flush:true,page_reload_persistence:true,score:1234560,initials:'AAA',errors};
  fs.writeFileSync(path.join(out,'result.json'),JSON.stringify(result,null,2)+'\n');console.log(JSON.stringify(result));
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
