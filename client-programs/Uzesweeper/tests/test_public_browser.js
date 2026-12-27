/* Two independent browser AVR clients against the real public Room service.
 * Input uses ordinary keyboard events. SRAM is read-only; delayed packets keep
 * their original bytes and are delivered through the live site's normal hook. */
const fs=require('node:fs'),path=require('node:path'),cp=require('node:child_process'),crypto=require('node:crypto'),assert=require('node:assert/strict');
let driver;try{driver=require('playwright');}catch(_){driver=require('playwright-core');}
const ROOT=path.resolve(__dirname,'..'),OUT=process.env.UZSW_BROWSER_OUTPUT||path.join(ROOT,'build/public-browser');fs.mkdirSync(OUT,{recursive:true});
const URL=process.env.UZSW_BROWSER_URL||'https://uzenet.us/try/';
const ROM_URL=process.env.UZSW_BROWSER_ROM_URL||'https://uzenet.us/downloads/uzesweeper-20261227-r8/uzesweeper.uze';
const symbols={};for(const line of cp.execFileSync('avr-nm',['-n',path.join(ROOT,'default/uzesweeper.elf')],{encoding:'utf8'}).split('\n')){const p=line.trim().split(/\s+/);if(p.length===3)symbols[p[2].replace(/\.lto_priv\.\d+$/,'')]=parseInt(p[0],16)&65535;}
const hash=data=>crypto.createHash('sha256').update(data).digest('hex');
const report={passed:false,public_url:URL,rom_url:ROM_URL,rom_sha256:hash(fs.readFileSync(path.join(ROOT,'default/uzesweeper.uze'))),input_method:'ordinary browser keyboard events; read-only AVR SRAM diagnostics',game_state_modified:false,browser_overlay_candidate:!!process.env.UZSW_BROWSER_STATUS_SCRIPT,local_candidate_rom:!!process.env.UZSW_BROWSER_ROM,cached_openings:[],sync_checks:[],actions:[],scenarios:[],errors:[]};
const pages=[],contexts=[];let browser,catalogGame=null;
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
async function install(page){await page.evaluate(s=>{
 window.swSymbols=s;const b=a=>Module._web_read_sram(a),w=a=>b(a)|(b(a+1)<<8),bytes=(a,n)=>Array.from({length:n},(_,i)=>b(a+i));
 const fnv=data=>{let h=2166136261;for(const v of data)h=Math.imul((h^v)>>>0,16777619)>>>0;return h.toString(16).padStart(8,'0');};
 const cell=(data,x,y)=>{const v=data[(x>>1)*20+y];return x&1?v&15:v>>4;};
 const video=()=>w(s.vsync_counter);
 const data=()=>{const started=b(s.flags)&4;return [...(started?bytes(s.field,300):Array(300).fill(0)),...bytes(s.viewfield,300),...bytes(s.safeRemaining,2),b(s.numflags),b(s.flags)&0x57,...(started?bytes(s.boardRandom,4):bytes(s.net+71,4)),b(s.boardAffectedMask),b(s.fwidth),b(s.fheight)];};
 window.swOpening=()=>({valid:!!b(s.openingCandidate+13),seed:bytes(s.openingCandidate,4),after:bytes(s.openingCandidate+4,4),cell:w(s.openingCandidate+8),width:b(s.openingCandidate+10),height:b(s.openingCandidate+11),mines:b(s.openingCandidate+12)});
 window.swSync=()=>{const tiles=bytes(s.vram+6*32+25,6),expected=[172,178,167,156,22],number=tiles[5]-144;
  const visible=number>=1&&number<=9&&expected.every((v,i)=>tiles[i]===v);
  return {state:b(s.net+104),since:w(s.net+102),age:(video()-w(s.net+102))&65535,visible,count:visible?number:0,tiles};};
 window.swSyncHistory=[];let previousSync='',wasSyncActive=false;
 function observeSync(){const active=b(s.net+87)===1&&b(s.onlineActive)===1&&(b(s.tile_table_lo)|(b(s.tile_table_hi)<<8))===s.GameTiles;if(active||wasSyncActive){const a=swSync(),key=[a.state,a.count].join(':');if(key!==previousSync){swSyncHistory.push({...a,video:video(),frame:Module._web_net_frame()});previousSync=key;}}wasSyncActive=active;requestAnimationFrame(observeSync);}requestAnimationFrame(observeSync);
 window.swCell=(x,y)=>cell(bytes(s.viewfield,300),x,y);
 window.swTile=(x,y)=>{const scale=b(s.flags)&64?1:2,offset=(7+(y+b(s.yoff))*scale)*32+1+(x+b(s.xoff))*scale;let v=b(s.vram+offset);if(v<9){const a=s.ram_tiles_restore+v*3;if(w(a)!==s.vram+offset)throw Error('RAM-tile restoration mismatch');v=b(a+2);}return v;};
 window.swExpected=value=>39+(b(s.flags)&64?60+value:value*4);
 window.swState=()=>{const n=s.net,action=(w(n+91)>>10)&7;return {video:video(),presented:Module._main_web_frame_count(),frame:Module._web_net_frame(),backend:Module._web_net_state(),uart:Module._web_net_uart_debug?.(),online:b(s.onlineActive),playing:b(n+87),failed:b(n+89),seat:b(n+83),count:b(n+85),pendingActions:b(n+85)+(w(s.coop+46)?1:0),inFlight:action,submitted:b(n+93),busy:b(n+95),applying:b(n+96),pending:!!(b(n+85)||w(s.coop+46)||b(n+95)||b(n+96)),hash:fnv(data()),flags:b(s.flags),seed:bytes(n+71,4),width:b(s.fwidth),height:b(s.fheight),mines:b(s.nummines),numflags:b(s.numflags),safe:w(s.safeRemaining),cursor:bytes(s.players,4),pad:w(s.players+6),seconds:w(s.seconds),rebinds:b(n+101),sync:swSync(),boardRandom:bytes(s.boardRandom,4),opening:swOpening(),status:document.querySelector('#networkStatus')?.textContent};};
 window.swFind=(safe=false,exclude=[])=>{const view=bytes(s.viewfield,300),field=bytes(s.field,300),x=b(s.players+2),y=b(s.players+3);let best=null,distance=Infinity;for(let cx=0;cx<b(s.fwidth);cx++)for(let cy=0;cy<b(s.fheight);cy++){if(cell(view,cx,cy)!==0||exclude.some(p=>p[0]===cx&&p[1]===cy))continue;const v=cell(field,cx,cy);if(safe&&!(v>=2&&v<=9))continue;const d=Math.abs(cx-x)+Math.abs(cy-y);if(d<distance){distance=d;best=[cx,cy,v];}}return best;};
 window.swWatch=null;
 Module.canvas.addEventListener('keydown',event=>startWatch(event),true);Module.canvas.addEventListener('keyup',event=>startWatch(event),true);
 function startWatch(event){const a=swWatch;if(!a||a.started||a.event!==event.type||a.key!==event.key)return;a.started=performance.now();a.video=video();a.before=fnv(data());a.frame=Module._web_net_frame();}
 function observe(){const a=swWatch;if(a?.started&&!a.result){if(swTile(...a.target)===swExpected(a.value)){a.result={local_video_fields:(video()-a.video)&65535,local_feedback_ms:Math.round((performance.now()-a.started)*10)/10,canonical_unchanged_at_feedback:fnv(data())===a.before,endpoint_frame_before:a.frame,endpoint_frame_at_feedback:Module._web_net_frame(),queued_actions:b(s.net+85),preview_busy:!!b(s.net+95),sync:swSync()};}else if(performance.now()-a.started>2000)a.result={error:'Local tile did not update within 2 seconds'};}requestAnimationFrame(observe);}requestAnimationFrame(observe);
 window.swHistory=[];window.swWire=[];window.swGaps=[];
 let wire=[],escaped=false,lastTag=-1,lastWall=performance.now(),grants=0,lastCaptured=-1,reply=[],replyEscaped=false;
 const requests=new Map();
 function valid(frame){let crc=0;for(const byte of frame){crc^=byte;for(let k=0;k<8;k++)crc=((crc<<1)^(crc&128?7:0))&255;}return crc===0;}
 const originalReply=Module.uzenetReply;
 Module.uzenetReply=value=>{
  if(value===126){
   if(reply.length===8&&reply[0]===177&&(reply[2]&~64)===128&&valid(reply)){
    const request=requests.get(reply[1]);
    if(request?.playing&&request.op===3&&!request.granted){request.granted=true;grants++;}
   }
   reply=[];replyEscaped=false;
  }else if(value===125)replyEscaped=true;
  else{reply.push(replyEscaped?value^32:value);replyEscaped=false;}
  if(originalReply)return originalReply(value);
 };
 const originalByte=Module.uzenetByte;
 Module.uzenetByte=value=>{
  if(value===126){
   if(wire.length>=4&&wire[0]===48&&valid(wire)){
    const fresh=wire[1]!==lastTag;
    swWire.push({tag:wire[1],op:wire[2],video:video(),frame:Module._web_net_frame(),grants});if(swWire.length>500)swWire.shift();
    if(fresh){
     lastTag=wire[1];requests.set(wire[1],{op:wire[2],playing:!!b(s.net+87),granted:false});
     // A fresh request after an actual RUN proves the preceding grant has
     // committed. NOT_READY retries use new tags without committing a step.
     // endpoint.frame can be ahead while a RUN is still in the AVR RX queue.
     if(wire[2]===3&&b(s.net+87)&&!b(s.net+96)&&grants!==lastCaptured){
      const raw=[...data(),...bytes(s.seconds,2)];lastCaptured=grants;
      swHistory.push({commit:grants,frame:Module._web_net_frame(),hash:fnv(raw),bytes:raw.map(v=>v.toString(16).padStart(2,'0')).join('')});
     }
    }
   }
   wire=[];escaped=false;
  }else if(value===125)escaped=true;
  else{wire.push(escaped?value^32:value);escaped=false;}
  if(originalByte)return originalByte(value);
 };
 const originalPacket=Module.uzenetPacket;
 window.swFault={delayMs:0,hold:false,held:[],delayed:0,sent:0};
 Module.uzenetPacket=(kind,payload)=>{const bytes=payload.slice();if(swFault.hold){swFault.held.push([kind,bytes]);return;}if(swFault.delayMs){swFault.delayed++;setTimeout(()=>{if(swFault.hold)swFault.held.push([kind,bytes]);else{swFault.sent++;originalPacket(kind,bytes);}},swFault.delayMs);}else{swFault.sent++;originalPacket(kind,bytes);}};
 window.swRelease=()=>{swFault.hold=false;for(const [kind,bytes] of swFault.held)originalPacket(kind,bytes);const n=swFault.held.length;swFault.held=[];return n;};
 window.swQueueTrace=[];
 if(s.__queueTrace){let last='';function observeQueue(){const n=s.net,q=Array.from({length:b(n+85)},(_,i)=>w(n+51+((b(n+84)+i)%8)*2));const players=bytes(s.players,38);const key=JSON.stringify([q,players.slice(5,14),players.slice(24,33)]);if(key!==last){swQueueTrace.push({video:video(),queue:q,inFlight:w(n+91),players,preview:bytes(s.preview+102,7),guard:b(n+86),state:swState()});last=key;}if(swQueueTrace.length>300)swQueueTrace.shift();requestAnimationFrame(observeQueue);}observeQueue();}
 setInterval(()=>{const now=performance.now();if(now-lastWall>200)swGaps.push({gap_ms:Math.round(now-lastWall),video:video()});lastWall=now;},20);
},{...symbols,__queueTrace:!!process.env.UZSW_QUEUE_TRACE});}
async function state(page){return page.evaluate(()=>swState());}
async function fields(page,n){const start=await page.evaluate(()=>swState().video);await page.waitForFunction(({start,n})=>((swState().video-start)&65535)>=n,{start,n},{timeout:Math.max(15000,n*100)});}
const masks={s:256,a:1,Enter:8,Space:4,ArrowDown:32,ArrowUp:16,ArrowLeft:64,ArrowRight:128};
async function tap(page,key){await page.locator('canvas').focus();await page.keyboard.down(key);await page.waitForFunction(mask=>swState().pad&mask,masks[key],{timeout:10000});await fields(page,3);await page.keyboard.up(key);await page.waitForFunction(mask=>!(swState().pad&mask),masks[key],{timeout:10000});await fields(page,3);}
async function move(page,target){for(let n=0;n<80;n++){const s=await state(page),[x,y]=s.cursor.slice(2);if(x===target[0]&&y===target[1])return;await tap(page,x<target[0]?'ArrowRight':x>target[0]?'ArrowLeft':y<target[1]?'ArrowDown':'ArrowUp');}throw Error('Could not reach cell '+target);}
async function healthy(){for(const p of pages){const s=await state(p);assert(s.online&&s.playing&&!s.failed,JSON.stringify(s));}}
async function settle(target,value,timeout=25000){const start=Date.now();while(Date.now()-start<timeout){await healthy();const states=await Promise.all(pages.map(state));if(states.every(s=>!s.pending)&&states[0].hash===states[1].hash&&(!target||await Promise.all(pages.map(p=>p.evaluate(({target,value})=>swCell(...target)===value,{target,value}))).then(a=>a.every(Boolean))))return {wall_ms:Date.now()-start,hash:states[0].hash};await sleep(40);}throw Error('Boards did not converge: '+JSON.stringify(await Promise.all(pages.map(state))));}
async function local(i,target,value,key,label,delayed=false,wait=true){const p=pages[i];await move(p,target);if(wait)await settle();await p.evaluate(({target,value,key})=>{swWatch={target,value,key,event:key==='s'?'keyup':'keydown'};},{target,value,key});await tap(p,key);await p.waitForFunction(()=>swWatch?.result,null,{timeout:4000});const feedback=await p.evaluate(()=>swWatch.result);assert(!feedback.error,JSON.stringify(feedback));if(wait)assert(!feedback.sync.visible,'Sync must stay hidden during immediate click feedback');assert(feedback.local_video_fields<=4,JSON.stringify(feedback));assert(feedback.local_feedback_ms<=125,JSON.stringify(feedback));if(delayed)assert(feedback.canonical_unchanged_at_feedback,JSON.stringify(feedback));const result={scenario:label,console:i,target,value,...feedback};report.actions.push(result);console.log('ACTION',label,i,feedback.local_video_fields,feedback.local_feedback_ms);return result;}
async function menuChoice(page,row){await tap(page,'Enter');await page.waitForFunction(()=>Module._web_read_sram(swSymbols.menuOpen)===1);await fields(page,4);for(let i=0;i<row;i++)await tap(page,'ArrowDown');await tap(page,'s');}

async function boot(i,rom){const c=await browser.newContext({viewport:{width:1100,height:950}});contexts.push(c);const p=await c.newPage();pages.push(p);if(process.env.UZSW_BROWSER_STATUS_SCRIPT)await p.route('**/try/uzenet-*.js*',r=>r.fulfill({path:path.resolve(process.env.UZSW_BROWSER_STATUS_SCRIPT),contentType:'application/javascript'}));p.on('pageerror',e=>report.errors.push(e.message));await p.goto(URL,{waitUntil:'domcontentloaded'});await p.waitForFunction(()=>window.Module?.ready,null,{timeout:60000});if(catalogGame){await p.locator('#gameLibrary option[value="'+catalogGame.id+'"]').waitFor({state:'attached'});await p.locator('#gameLibrary').selectOption(String(catalogGame.id));await p.locator('#loadGame').click();await p.waitForFunction(()=>document.querySelector('#status').textContent.startsWith('Loaded Uzesweeper'),null,{timeout:30000});}else await p.locator('#rom').setInputFiles({name:'uzesweeper.uze',mimeType:'application/octet-stream',buffer:rom});await p.waitForTimeout(1400);await install(p);await p.waitForFunction(()=>{const r=a=>Module._web_read_sram(a);return (r(swSymbols.flags)&32)&&r(swSymbols.fwidth)===0&&r(swSymbols.skill)===1&&r(swSymbols.Screen)===8;},null,{timeout:60000});await fields(p,64);await p.screenshot({path:path.join(OUT,`title-${i+1}.png`)});await p.locator('#guest').click();await p.waitForFunction(()=>document.querySelector('#online').textContent==='Disconnect',null,{timeout:30000});
 // Current emulators auto-enable SNES Mouse from the ROM header. Select pad
 // through the ordinary F6 shortcut before this keyboard-driven test.
 // The game requires eight clean pad reports before accepting a mouse-to-pad
 // replacement, so a malformed mouse packet cannot manufacture a pad click.
 for(let n=0;n<6&&(await p.evaluate(()=>Module._web_read_sram(swSymbols.inputDevice)))===1;n++){await p.locator('canvas').focus();await p.keyboard.press('F6');await fields(p,12);}
 assert.equal(await p.evaluate(()=>Module._web_read_sram(swSymbols.inputDevice)),0,'Keyboard test requires pad mode');
 // A real mouse may have hovered LEVEL before switching devices. Navigate
 // from the visible selection rather than assuming the initial marker.
 for(let n=0;n<3;n++){const first=await p.evaluate(()=>Module._web_read_sram(swSymbols.vram+12*32+5)===177);if(first)break;await tap(p,'ArrowDown');}
 // Pick Expert and UzeNet directly on the title, with ordinary controls.
 await tap(p,'ArrowRight');assert.equal((await p.evaluate(()=>Module._web_read_sram(swSymbols.skill))),2);
 await tap(p,'ArrowDown');await tap(p,'s');console.log('BOOT',i,JSON.stringify(await state(p)));return p;}

async function checkHistory(label){const histories=await Promise.all(pages.map(p=>p.evaluate(()=>JSON.stringify(swHistory.map(v=>({commit:v.commit,frame:v.frame,hash:v.hash}))))));const h=histories.map(JSON.parse),other=new Map(h[1].map(v=>[v.commit,v]));let matches=0;for(const a of h[0]){const b=other.get(a.commit);if(!b)continue;assert.equal(a.hash,b.hash,'Committed board mismatch at step '+a.commit+' in '+label);matches++;}assert(matches>=10,'Too few matching committed checkpoints');return matches;}
async function opening(i,label){await Promise.all(pages.map(p=>fields(p,8)));const p=pages[i];for(const page of pages)await page.evaluate(()=>{swFault.delayMs=250;});await settle();const root=(await state(p)).cursor.slice(2);await local(i,root,1,'s',label,true);await p.waitForFunction(()=>swOpening().valid,null,{timeout:3000});const predicted=await p.evaluate(()=>swOpening());assert.equal(predicted.cell,(root[1]<<5)|root[0]);await settle(root,1);const confirmed=await state(p);assert.deepEqual(confirmed.boardRandom,predicted.after);assert.equal(confirmed.opening.valid,false);report.cached_openings.push({console:i,target:root,predicted,confirmed:confirmed.boardRandom,consumed:true});for(const page of pages)await page.evaluate(()=>{swFault.delayMs=0;});}
(async()=>{try{let rom;if(process.env.UZSW_BROWSER_ROM)rom=fs.readFileSync(process.env.UZSW_BROWSER_ROM);else{const response=await fetch(ROM_URL);assert(response.ok);rom=Buffer.from(await response.arrayBuffer());}assert.equal(hash(rom),report.rom_sha256,'ROM differs from ELF build');if(!process.env.UZSW_BROWSER_ROM){const response=await fetch(new globalThis.URL('/api/roms',URL));assert(response.ok);const listed=await response.json();catalogGame=listed.roms.find(g=>g.room_rom_id==='UZSWPR01');assert(catalogGame,'Uzesweeper is missing from the browser game catalog');assert.equal(catalogGame.sha256,report.rom_sha256,'Browser library points at a different build');report.catalog={id:catalogGame.id,title:catalogGame.title,version:catalogGame.version,sha256:catalogGame.sha256};report.rom_load_method='actual game-library dropdown and Load selected game button';}
 browser=await driver.chromium.launch({executablePath:process.env.UZSW_CHROMIUM,headless:true,args:['--no-sandbox','--mute-audio','--disable-dev-shm-usage','--disable-background-timer-throttling','--disable-renderer-backgrounding','--disable-backgrounding-occluded-windows']});report.browser=await browser.version();
 await boot(0,rom);await boot(1,rom);for(const p of pages)await p.waitForFunction(()=>swState().playing&&!swState().failed,null,{timeout:45000});await fields(pages[0],6);await settle();report.joined=await Promise.all(pages.map(state));console.log('JOINED',JSON.stringify(report.joined));
 await opening(0,'first-opening');report.scenarios.push({name:'first-opening',passed:true,states:await Promise.all(pages.map(state))});
 for(const [name,delay] of [['public',0],['delayed-public',250]]){for(const p of pages)await p.evaluate(delay=>{swFault.delayMs=delay;},delay);await settle();for(let i=0;i<2;i++){const chosen=await pages[i].evaluate(()=>swFind());assert(chosen);const target=chosen.slice(0,2);for(const [value,label] of [[13,'flag'],[14,'question'],[0,'unmark']]){await local(i,target,value,'a',name+'-'+label,delay>0);await settle(target,value);}const safe=await pages[i].evaluate(()=>swFind(true));assert(safe);await local(i,safe.slice(0,2),safe[2],'s',name+'-reveal',delay>0);await settle(safe.slice(0,2),safe[2]);}report.scenarios.push({name,packet_delay_ms:delay,matching_checkpoints:await checkHistory(name),passed:true});console.log('PASS',name);}
 // Simultaneous competing marks must reconcile to one FLAG on both boards.
 const chosen=await pages[0].evaluate(()=>swFind()),target=chosen.slice(0,2);for(const p of pages)await move(p,target);await settle();await Promise.all(pages.map(p=>p.locator('canvas').focus()));await Promise.all(pages.map(p=>p.keyboard.down('a')));await Promise.all(pages.map(p=>fields(p,3)));await Promise.all(pages.map(p=>p.keyboard.up('a')));await Promise.all(pages.map(p=>fields(p,3)));await settle(target,13);report.scenarios.push({name:'competing-marks',passed:true});
 // Retain actual outbound packets briefly while collecting four local clicks.
 const backlogCell=await pages[1].evaluate(()=>swFind(true)),backlogTarget=backlogCell.slice(0,2);await move(pages[1],backlogTarget);await settle();
 const flagsBefore=(await state(pages[0])).numflags,heldAt=Date.now();for(const p of pages)await p.evaluate(()=>{swFault.hold=true;});let peak=0;
 for(const [value,label] of [[13,'flag'],[14,'question'],[0,'unmark']]){await local(1,backlogTarget,value,'a','outage-'+label,true,false);peak=Math.max(peak,(await state(pages[1])).count);}
 await local(1,backlogTarget,backlogCell[2],'s','outage-reveal',true,false);peak=Math.max(peak,(await state(pages[1])).count);assert(peak>=2,'Outage did not build a real action backlog');
 const cursorBefore=(await state(pages[1])).cursor;await tap(pages[1],backlogTarget[0]<29?'ArrowRight':'ArrowLeft');const cursorAfter=(await state(pages[1])).cursor;assert.notDeepEqual(cursorBefore,cursorAfter,'Local movement stopped during outage');
 await pages[1].waitForFunction(()=>swSync().visible,null,{timeout:4000});const during=await state(pages[1]);assert(during.sync.age>=12,'Sync appeared before its delay');assert.equal(during.sync.count,during.pendingActions,'Sync count must include queued and in-flight actions');
 const syncScreenshot=path.join(OUT,'sync-pending.png');await pages[1].screenshot({path:syncScreenshot});
 await sleep(Math.max(0,1500-(Date.now()-heldAt)));const heldMs=Date.now()-heldAt;const heldPackets=await Promise.all(pages.map(p=>p.evaluate(()=>swRelease())));await settle(backlogTarget,backlogCell[2]);assert.equal((await state(pages[0])).numflags,flagsBefore);
 await pages[1].waitForFunction(()=>swSync().state===0&&!swSync().visible,null,{timeout:3000});const after=await state(pages[1]);assert(!after.pending&&after.sync.count===0);report.sync_checks.push({name:'delayed-display-and-drain',during:during.sync,pending_actions:during.pendingActions,after:after.sync,passed:true});
 report.scenarios.push({name:'queued-outage',passed:true,held_ms:heldMs,held_packets:heldPackets,peak_queued_actions:peak,cursor_before:cursorBefore,cursor_after:cursorAfter,states:await Promise.all(pages.map(state))});console.log('PASS queued-outage');
 // A menu must keep accepting network commits and render the current board on return.
 for(const p of pages)await p.evaluate(()=>{swFault.delayMs=0;});await settle();
 await tap(pages[0],'Enter');await fields(pages[0],5);
 assert.equal(await pages[0].evaluate(()=>Module._web_read_sram(swSymbols.menuOpen)),1);
 const menuTarget=await pages[1].evaluate(()=>swFind(true));assert(menuTarget);
 await local(1,menuTarget.slice(0,2),menuTarget[2],'s','remote-reveal-during-menu');await settle(menuTarget.slice(0,2),menuTarget[2]);
 await fields(pages[0],480);await fields(pages[0],480);await healthy();
 assert.equal(await pages[0].evaluate(()=>Module._web_read_sram(swSymbols.menuOpen)),1);
 await tap(pages[0],'a');await settle();
 assert.equal(await pages[0].evaluate(()=>Module._web_read_sram(swSymbols.menuOpen)),0);
 assert.equal(await pages[0].evaluate(({target,value})=>swTile(...target)===swExpected(value),{target:menuTarget.slice(0,2),value:menuTarget[2]}),true);
 report.scenarios.push({name:'menu-keeps-network-live',passed:true,open_video_fields:960,remote_reveal:menuTarget});
 const oldSeed=(await state(pages[0])).seed;await menuChoice(pages[0],1);await pages[1].waitForFunction(()=>Module._web_read_sram(swSymbols.coop+20)!==0,null,{timeout:15000});await menuChoice(pages[1],1);for(const p of pages)await p.waitForFunction(()=>!(swState().flags&4)&&swState().playing,null,{timeout:15000});await settle();const restarted=await Promise.all(pages.map(state));assert.notDeepEqual(restarted[0].seed,oldSeed);for(const p of pages)assert(await p.evaluate(()=>Array.from({length:300},(_,i)=>Module._web_read_sram(swSymbols.viewfield+i)).every(v=>v===0)));
 report.scenarios.push({name:'shared-restart',passed:true,states:restarted});await opening(1,'blue-first-opening');
 for(let i=0;i<2;i++)await pages[i].screenshot({path:path.join(OUT,`board-${i+1}.png`)});
 report.matching_committed_checkpoints=await checkHistory('final');report.final_states=await Promise.all(pages.map(state));assert(report.final_states.every(s=>s.sync.state===0&&!s.sync.visible),'No indicator may survive the confirmed opening or restart');report.browser_status_warning=report.final_states.some(s=>/UzeNet E3/.test(s.status));assert.equal(report.browser_status_warning,false,'Recovered gameplay must clear the stale E3 status');assert(report.final_states.every(s=>s.status.includes('match connected')),'Both recovered banners must show the connected state');report.packet_delays=await Promise.all(pages.map(p=>p.evaluate(()=>({delayed:swFault.delayed,sent:swFault.sent}))));assert.equal(report.errors.length,0,report.errors.join('\n'));
 // End the shared game through its real quit fence before closing guests.
 for(const p of pages)await p.evaluate(()=>{swFault.delayMs=0;});await menuChoice(pages[0],2);for(const p of pages)await p.waitForFunction(()=>!swState().online,null,{timeout:20000});report.clean_leave=true;
 for(const p of pages)assert.equal(await p.evaluate(()=>Module._web_read_sram(swSymbols.menuOpen)),0);
 report.title_menu={direct_online_entry:true,expert_selected_before_join:true,board_preserved_after_online_leave:true};
 await fields(pages[0],64);await pages[0].screenshot({path:path.join(OUT,'board-after-leave.png')});
 report.sync_histories=(await Promise.all(pages.map(p=>p.evaluate(()=>JSON.stringify(swSyncHistory))))).map(JSON.parse);for(const history of report.sync_histories)assert(history.every(e=>!e.visible||e.age>=12),'Indicator painted before the delay');const histories=await Promise.all(pages.map(p=>p.evaluate(()=>JSON.stringify(swHistory))));const exact=histories.map(JSON.parse),second=new Map(exact[1].map(v=>[v.commit,v]));let checked=0;for(const a of exact[0]){const b=second.get(a.commit);if(b){assert.equal(a.bytes,b.bytes,'Exact canonical bytes differed at '+a.commit);checked++;}}report.exact_matching_checkpoints=checked;assert(checked>=10);
 report.passed=true;console.log('PASS two public browser AVR clients',checked,'exact committed checkpoints');
 }finally{for(let i=0;i<pages.length;i++)try{fs.writeFileSync(path.join(OUT,`player-${i+1}.json`),await pages[i].evaluate(()=>JSON.stringify({state:swState(),history:swHistory,sync:swSyncHistory,wire:swWire,gaps:swGaps,queue:swQueueTrace})));}catch(_){}fs.writeFileSync(path.join(OUT,'result.json'),JSON.stringify(report,null,2)+'\n');if(browser)await browser.close();}})().catch(e=>{report.failure=String(e);fs.writeFileSync(path.join(OUT,'result.json'),JSON.stringify(report,null,2)+'\n');console.error(e);process.exitCode=1;});
