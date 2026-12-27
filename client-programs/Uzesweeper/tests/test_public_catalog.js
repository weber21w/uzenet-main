/* Verify the published library path, including its appended audio bank. */
const fs=require('node:fs'),path=require('node:path'),Module=require('node:module');
const source=fs.readFileSync(path.join(__dirname,'test_public_browser.js'),'utf8');
const start=source.indexOf('(async()=>{try{let rom;');
const test=String.raw`
(async()=>{try{
 assert(!process.env.UZSW_BROWSER_ROM,'Published catalog check must use the actual library');
 const response=await fetch(ROM_URL);assert(response.ok);const rom=Buffer.from(await response.arrayBuffer());
 assert.equal(hash(rom),report.rom_sha256);
 const library=await fetch(new globalThis.URL('/api/roms',URL));assert(library.ok);
 catalogGame=(await library.json()).roms.find(g=>g.room_rom_id==='UZSWPR01');
 assert(catalogGame);assert.equal(catalogGame.sha256,report.rom_sha256);
 report.catalog={id:catalogGame.id,title:catalogGame.title,version:catalogGame.version,sha256:catalogGame.sha256};
 report.rom_load_method='actual game-library dropdown and Load selected game button';
 browser=await driver.chromium.launch({executablePath:process.env.UZSW_CHROMIUM,headless:true,args:['--no-sandbox','--mute-audio','--disable-dev-shm-usage','--disable-background-timer-throttling','--disable-renderer-backgrounding','--disable-backgrounding-occluded-windows']});
 await boot(0,rom);await boot(1,rom);
 for(const p of pages)await p.waitForFunction(()=>swState().playing&&!swState().failed,null,{timeout:45000});
 await settle();
 for(const p of pages)assert.equal(await p.evaluate(()=>Module._web_read_sram(swSymbols.pce_ready)),1,'Embedded music bank did not open');
 await opening(0,'published-opening');
 const chosen=await pages[1].evaluate(()=>swFind());
 await local(1,chosen.slice(0,2),13,'a','published-flag');await settle(chosen.slice(0,2),13);
 report.final_states=await Promise.all(pages.map(state));
 assert.equal(report.final_states[0].hash,report.final_states[1].hash);
 report.published_audio_bank_ready=true;report.passed=true;
 for(let i=0;i<pages.length;i++)await pages[i].screenshot({path:path.join(OUT,'published-client-'+i+'.png')});
 console.log('PASS published catalog entry',catalogGame.id,catalogGame.version,'two matching boards and embedded music bank');
 }finally{
 fs.writeFileSync(path.join(OUT,'result.json'),JSON.stringify(report,null,2)+'\n');
 if(browser)await browser.close();
 }})().catch(e=>{report.failure=String(e);fs.writeFileSync(path.join(OUT,'result.json'),JSON.stringify(report,null,2)+'\n');console.error(e);process.exitCode=1;});`;
const runner=new Module(__filename,module);runner.filename=__filename;runner.paths=module.paths;
runner._compile(source.slice(0,start)+test,__filename);
