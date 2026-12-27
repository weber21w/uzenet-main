/* Targeted packet-outage diagnostic: real controls, read-only queue snapshots. */
const fs=require('node:fs'),path=require('node:path'),Module=require('node:module');
const source=fs.readFileSync(path.join(__dirname,'test_public_browser.js'),'utf8');
const start=source.indexOf('(async()=>{try{let rom;');
const test=String.raw`
(async()=>{try{
 const rom=fs.readFileSync(process.env.UZSW_BROWSER_ROM);assert.equal(hash(rom),report.rom_sha256);
 browser=await driver.chromium.launch({executablePath:process.env.UZSW_CHROMIUM,headless:true,args:['--no-sandbox','--mute-audio','--disable-dev-shm-usage','--disable-background-timer-throttling','--disable-renderer-backgrounding','--disable-backgrounding-occluded-windows']});
 await boot(0,rom);await boot(1,rom);for(const p of pages)await p.waitForFunction(()=>swState().playing&&!swState().failed,null,{timeout:45000});await settle();await opening(0,'opening');
 for(const p of pages)await p.evaluate(()=>{window.queueTrace=[];let last='';function observe(){const s=swSymbols,b=a=>Module._web_read_sram(a),n=s.net;const q=Array.from({length:b(n+85)},(_,i)=>{const a=n+51+((b(n+84)+i)%8)*2;return b(a)|(b(a+1)<<8);});const item={video:swState().video,queue:q,flight:b(n+91)|(b(n+92)<<8),players:Array.from({length:38},(_,i)=>b(s.players+i)),preview:Array.from({length:109},(_,i)=>b(s.preview+i)),guard:b(n+86),state:swState()};const key=JSON.stringify([q,item.players.slice(6,14),item.guard]);if(last!==key){queueTrace.push(item);last=key;}if(queueTrace.length>300)queueTrace.shift();requestAnimationFrame(observe);}observe();});
 for(let cycle=0;cycle<8;cycle++){
 for(const p of pages)await p.evaluate(()=>{swFault.delayMs=250;});await settle();
 const shared=await pages[0].evaluate(()=>swFind());assert(shared);for(const p of pages)await move(p,shared.slice(0,2));await settle();
 await Promise.all(pages.map(p=>p.locator('canvas').focus()));await Promise.all(pages.map(p=>p.keyboard.down('a')));await Promise.all(pages.map(p=>fields(p,3)));await Promise.all(pages.map(p=>p.keyboard.up('a')));await Promise.all(pages.map(p=>fields(p,3)));await settle(shared.slice(0,2),14);
 const target=await pages[1].evaluate(()=>swFind(true));assert(target);await move(pages[1],target.slice(0,2));await settle();
 for(const p of pages)await p.evaluate(()=>{swFault.hold=true;});
 for(const [value,label] of [[13,'flag'],[14,'question'],[0,'unmark']])await local(1,target.slice(0,2),value,'a',cycle+'-'+label,true,false);
 await local(1,target.slice(0,2),target[2],'s',cycle+'-reveal',true,false);
 await fields(pages[1],100);for(const p of pages)await p.evaluate(()=>swRelease());await settle();
 console.log('PASS outage cycle',cycle);report.scenarios.push({cycle,passed:true});
 }
 report.passed=true;
 }finally{for(let i=0;i<pages.length;i++)try{fs.writeFileSync(path.join(OUT,'player-'+i+'.json'),await pages[i].evaluate(()=>JSON.stringify({state:swState(),trace:queueTrace,wire:swWire})));}catch(_){}fs.writeFileSync(path.join(OUT,'result.json'),JSON.stringify(report,null,2)+'\n');if(browser)await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});`;
const runner=new Module(__filename,module);runner.filename=__filename;runner.paths=module.paths;runner._compile(source.slice(0,start)+test,__filename);
