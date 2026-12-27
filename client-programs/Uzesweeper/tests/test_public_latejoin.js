/* Real AVR host plays before a second public browser joins. Shared helpers use
 * keyboard events and read-only SRAM diagnostics; only packet delivery is delayed. */
const fs=require('node:fs'),path=require('node:path'),Module=require('node:module');
const source=fs.readFileSync(path.join(__dirname,'test_public_browser.js'),'utf8');
const start=source.indexOf('(async()=>{try{let rom;');if(start<0)throw Error('Browser helper boundary changed');
const test=String.raw`
async function world(page){return page.evaluate(()=>{
 const b=a=>Module._web_read_sram(a),w=a=>b(a)|(b(a+1)<<8),s=swSymbols,bytes=(a,n)=>Array.from({length:n},(_,i)=>b(a+i));
 return {field:bytes(s.field,300),view:bytes(s.viewfield,300),safe:w(s.safeRemaining),flags:b(s.flags)&0x57,marks:b(s.numflags),random:bytes(s.boardRandom,4),affected:b(s.boardAffectedMask),width:b(s.fwidth),height:b(s.fheight),seconds:w(s.seconds),lobby:b(s.net+132),handoff:b(s.net+133),playing:b(s.net+87),seed:bytes(s.net+71,4)};
});}
function boardOnly(w){const {seconds,lobby,handoff,playing,...board}=w;return board;}
(async()=>{try{
 const rom=process.env.UZSW_BROWSER_ROM?fs.readFileSync(process.env.UZSW_BROWSER_ROM):Buffer.from(await (await fetch(ROM_URL)).arrayBuffer());
 assert.equal(hash(rom),report.rom_sha256);
 if(!process.env.UZSW_BROWSER_ROM){const response=await fetch(new globalThis.URL('/api/roms',URL));assert(response.ok);catalogGame=(await response.json()).roms.find(g=>g.room_rom_id==='UZSWPR01');assert(catalogGame);assert.equal(catalogGame.sha256,report.rom_sha256);report.catalog={id:catalogGame.id,title:catalogGame.title,version:catalogGame.version,sha256:catalogGame.sha256};report.rom_load_method='actual game-library dropdown and Load selected game button';}
 browser=await driver.chromium.launch({executablePath:process.env.UZSW_CHROMIUM,headless:true,args:['--no-sandbox','--mute-audio','--disable-dev-shm-usage','--disable-background-timer-throttling','--disable-renderer-backgrounding','--disable-backgrounding-occluded-windows']});report.browser=await browser.version();
 await boot(0,rom);await fields(pages[0],40);
 report.published_audio=await pages[0].evaluate(()=>{const s=swSymbols,b=a=>Module._web_read_sram(a);return {ready:b(s.pce_ready),mode:b(s.pce_mix_mode)};});
 assert.equal(report.published_audio.ready,1,'Published catalog load must expose the embedded audio bank on virtual SD');
 const waiting=await pages[0].evaluate(()=>{const b=a=>Module._web_read_sram(a),s=swSymbols;return {title:Array.from({length:11},(_,i)=>b(s.vram+11*32+6+i)),back:Array.from({length:21},(_,i)=>b(s.vram+17*32+5+i))};});
 const textTiles=text=>Array.from(text,c=>c===' '?22:c.charCodeAt(0)+89);
 assert.deepEqual(waiting.title,textTiles('UZENET COOP'));assert.deepEqual(waiting.back,textTiles('B OR RIGHT CLICK BACK'));
 await pages[0].screenshot({path:path.join(OUT,'waiting.png')});report.waiting_text=waiting;
 await tap(pages[0],'s');await pages[0].waitForFunction(()=>Module._web_read_sram(swSymbols.net+132)===1&&!swState().playing,null,{timeout:10000});await fields(pages[0],6);
 assert.equal(pages.length,1);assert.equal((await state(pages[0])).online,1);
 const root=(await state(pages[0])).cursor.slice(2);await local(0,root,1,'s','solo-first-reveal',false,false);
 // The protected root paints before generation/flood completes. Choose the
 // following mark only after the canonical opening stops changing.
 let lastOpening='',stableOpening=0;
 for(let n=0;n<40&&stableOpening<6;n++){await fields(pages[0],2);const opening=await state(pages[0]);assert(opening.online&&!opening.failed);stableOpening=(opening.flags&4)&&opening.hash===lastOpening?stableOpening+2:0;lastOpening=opening.hash;}
 assert(stableOpening>=6,'Initial opening did not finish');
 let chosen=await pages[0].evaluate(()=>swFind());assert(chosen);await local(0,chosen.slice(0,2),13,'a','solo-flag',false,false);await local(0,chosen.slice(0,2),14,'a','solo-question',false,false);
 chosen=await pages[0].evaluate(()=>swFind());assert(chosen);await local(0,chosen.slice(0,2),13,'a','solo-retained-flag',false,false);
 for(let n=0;n<2;n++){const safe=await pages[0].evaluate(()=>swFind(true));assert(safe);await local(0,safe.slice(0,2),safe[2],'s','solo-reveal',false,false);}
 await fields(pages[0],150);const before=await world(pages[0]);assert(before.lobby&&!before.playing&&before.seconds>=2&&before.marks===1);
 assert(before.view.some(v=>(v&15)===14||(v>>4)===14));
 await pages[0].screenshot({path:path.join(OUT,'host-before-join.png')});report.before_join=before;console.log('PASS host playing alone with retained flag/question and elapsed time',before.seconds);
 await pages[0].evaluate(()=>{window.swJoinPhases=[];let previous='';function observeJoin(){const b=a=>Module._web_read_sram(a),n=swSymbols.net;const phase=[b(n+132),b(n+133),b(n+87)].join(':');if(phase!==previous){swJoinPhases.push({phase,wall_ms:performance.now(),video:swState().video});previous=phase;}requestAnimationFrame(observeJoin);}observeJoin();});
 const joinedAt=Date.now();await boot(1,rom);
 await pages[0].waitForFunction(()=>{const b=a=>Module._web_read_sram(a),n=swSymbols.net;return b(n+132)&&b(n+133)&&!b(n+87);},null,{timeout:30000});
 const heldAt=Date.now();await pages[0].evaluate(()=>{swFault.hold=true;});
 const expected=JSON.parse(JSON.stringify(before));
 function changeExpected(target,value){const [x,y]=target,at=(x>>1)*20+y;if(x&1)expected.view[at]=(expected.view[at]&240)|value;else expected.view[at]=(expected.view[at]&15)|(value<<4);if(value===13)expected.marks++;else expected.safe--;}
 const handoffMark=await pages[0].evaluate(()=>swFind());assert(handoffMark);await local(0,handoffMark.slice(0,2),13,'a','handoff-flag',true,false);changeExpected(handoffMark,13);
 const handoffReveal=await pages[0].evaluate(exclude=>swFind(true,[exclude]),handoffMark);assert(handoffReveal);await local(0,handoffReveal.slice(0,2),handoffReveal[2],'s','handoff-reveal',true,false);changeExpected(handoffReveal,handoffReveal[2]);
 if(Date.now()-heldAt<1500)await sleep(1500-(Date.now()-heldAt));
 const delivery=await pages[0].evaluate(()=>{const dropped=swFault.held.length?1:0;if(dropped)swFault.held.shift();return {dropped_packets:dropped,released_packets:swRelease()};});assert.equal(delivery.dropped_packets,1);report.handoff_packet_hold={wall_ms:Date.now()-heldAt,...delivery};
 for(const p of pages)await p.waitForFunction(()=>swState().playing&&!swState().failed,null,{timeout:90000});
 await settle();const after=await Promise.all(pages.map(world));assert.deepEqual(boardOnly(after[0]),boardOnly(expected),'Host progress or handoff inputs changed at join');assert.deepEqual(boardOnly(after[1]),boardOnly(expected),'Late join did not inherit the exact board and handoff actions');assert(after.every(w=>!w.lobby&&!w.handoff&&w.seconds>=before.seconds));
 report.late_join={passed:true,join_wall_ms:Date.now()-joinedAt,preserved_opened_cells_flags_questions:true,preserved_minefield_and_prng:true,preserved_remaining_counter:true,preserved_elapsed_time:true,handoff_inputs_responsive:true,after};
 report.join_phases=await pages[0].evaluate(()=>swJoinPhases);
 for(let i=0;i<2;i++)await pages[i].screenshot({path:path.join(OUT,'after-join-'+(i+1)+'.png')});console.log('PASS late join exact board preserved');
 for(const p of pages)await p.evaluate(()=>{swFault.delayMs=250;});
 for(let i=0;i<2;i++){
  const mark=await pages[i].evaluate(()=>swFind());assert(mark);await local(i,mark.slice(0,2),13,'a','paired-delayed-flag',true);await settle(mark.slice(0,2),13);
  const safe=await pages[i].evaluate(()=>swFind(true));assert(safe);await local(i,safe.slice(0,2),safe[2],'s','paired-delayed-reveal',true);await settle(safe.slice(0,2),safe[2]);
 }
 report.matching_committed_checkpoints=await checkHistory('late-join-delayed');
 for(const p of pages)await p.evaluate(()=>{swFault.delayMs=0;});await menuChoice(pages[0],2);for(const p of pages)await p.waitForFunction(()=>!swState().online,null,{timeout:20000});report.clean_leave=true;
 const final=await Promise.all(pages.map(world));assert.deepEqual(boardOnly(final[0]),boardOnly(final[1]));assert.equal(final[0].seconds,final[1].seconds);
 report.final_worlds=final;assert.equal(report.errors.length,0);report.passed=true;console.log('PASS public late join, delayed paired inputs and shared leave');
 }finally{
 for(let i=0;i<pages.length;i++)try{fs.writeFileSync(path.join(OUT,'player-'+(i+1)+'.json'),await pages[i].evaluate(()=>JSON.stringify({state:swState(),history:swHistory,sync:swSyncHistory,wire:swWire,gaps:swGaps})));}catch(_){}
 fs.writeFileSync(path.join(OUT,'result.json'),JSON.stringify(report,null,2)+'\n');if(browser)await browser.close();
 }})().catch(e=>{report.failure=String(e);fs.writeFileSync(path.join(OUT,'result.json'),JSON.stringify(report,null,2)+'\n');console.error(e);process.exitCode=1;});
`;
const runner=new Module(__filename,module);runner.filename=__filename;runner.paths=module.paths;runner._compile(source.slice(0,start)+test,__filename);
