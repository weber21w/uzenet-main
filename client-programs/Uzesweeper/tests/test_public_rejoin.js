/* Re-enter online twice while preserving an existing field after UART handoffs. */
const fs=require('node:fs'),path=require('node:path'),Module=require('node:module');
const source=fs.readFileSync(path.join(__dirname,'test_public_browser.js'),'utf8'),start=source.indexOf('(async()=>{try{let rom;');
const test=String.raw`
(async()=>{try{
 const rom=fs.readFileSync(process.env.UZSW_BROWSER_ROM);assert.equal(hash(rom),report.rom_sha256);
 browser=await driver.chromium.launch({executablePath:process.env.UZSW_CHROMIUM,headless:true,args:['--no-sandbox','--mute-audio','--disable-dev-shm-usage','--disable-background-timer-throttling','--disable-renderer-backgrounding','--disable-backgrounding-occluded-windows']});
 await boot(0,rom);await boot(1,rom);for(const p of pages)await p.waitForFunction(()=>swState().playing&&!swState().failed,null,{timeout:45000});await settle();await opening(0,'opening');
 for(let cycle=0;cycle<2;cycle++){
  await menuChoice(pages[0],2);for(const p of pages)await p.waitForFunction(()=>!swState().online,null,{timeout:20000});for(const p of pages)await fields(p,10);
  const before=await Promise.all(pages.map(state));assert.equal(before[0].hash,before[1].hash);
  // The browser owns guest tickets. Follow its real reconnect flow after
  // the preceding match ended; keep the AVR board running throughout.
  for(const p of pages){
   if((await p.locator('#online').textContent()).trim()==='Disconnect')await p.locator('#online').click();
   await p.locator('#guest').click();
   await p.waitForFunction(()=>document.querySelector('#online').textContent==='Disconnect',null,{timeout:30000});
  }
  for(const p of pages){await menuChoice(p,2);await p.waitForFunction(()=>swState().online,null,{timeout:15000});}
  for(const p of pages)await p.waitForFunction(()=>swState().playing&&!swState().failed,null,{timeout:60000});await settle();const after=await Promise.all(pages.map(state));
  assert.equal(after[0].hash,before[0].hash,'Existing field changed on rejoin');assert.equal(after[1].hash,before[1].hash);
  const mark=await pages[cycle].evaluate(()=>swFind());await local(cycle,mark.slice(0,2),13,'a','rejoin-flag-'+cycle);await settle(mark.slice(0,2),13);
  report.scenarios.push({name:'preserved-rejoin-'+cycle,passed:true,before,after});console.log('PASS rejoin',cycle);
 }
 report.passed=true;
 }finally{for(let i=0;i<pages.length;i++)try{fs.writeFileSync(path.join(OUT,'player-'+i+'.json'),await pages[i].evaluate(()=>JSON.stringify({state:swState(),wire:swWire})));}catch(_){}fs.writeFileSync(path.join(OUT,'result.json'),JSON.stringify(report,null,2)+'\n');if(browser)await browser.close();}
})().catch(e=>{report.failure=String(e);fs.writeFileSync(path.join(OUT,'result.json'),JSON.stringify(report,null,2)+'\n');console.error(e);process.exitCode=1;});`;
const runner=new Module(__filename,module);runner.filename=__filename;runner.paths=module.paths;runner._compile(source.slice(0,start)+test,__filename);
