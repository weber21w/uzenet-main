/* Independent AVR cartridges and the real public Room: one to two to four
 * human-owned seats, with CPU inheritance at intermission.
 * Automated human seats send controller events only. SRAM is read-only.
 * No teleporting, timer/finish patches, fake network replies or account keys. */
const fs=require('node:fs'),path=require('node:path'),cp=require('node:child_process'),assert=require('node:assert/strict'),crypto=require('node:crypto');
const {chromium}=require('playwright');
const ROOT=path.resolve(__dirname,'..'),OUT=process.env.UFO_PUBLIC_OUTPUT||path.join(ROOT,'release/public-gp');fs.mkdirSync(OUT,{recursive:true});
const PUBLIC_URL=process.env.UFO_PUBLIC_URL||'https://uzenet.us/try/';
const rom=fs.readFileSync(process.env.UFO_PUBLIC_ROM||path.join(ROOT,'default/UfoRace.uze'));
const syms={},sizes={};for(const line of cp.execFileSync('avr-nm',['-S',process.env.UFO_PUBLIC_ELF||path.join(ROOT,'default/UfoRace.elf')],{encoding:'utf8'}).split('\n')){const p=line.trim().split(/\s+/);if(p.length>=3){syms[p.at(-1)]=parseInt(p[0],16)&65535;if(p.length===4)sizes[p.at(-1)]=parseInt(p[1],16);}}
assert.equal(sizes.g_players,116,'AVR player layout changed');assert.equal(sizes.g_series,52,'AVR series layout changed');
const sine=fs.readFileSync(path.join(ROOT,'UfoRaceData.inc'),'utf8').match(/uforace_sin256\[256\]\s*=\s*\{([\s\S]*?)\}/)[1].match(/-?\d+/g).map(Number);
const initialPlayers=Number(process.env.UFO_INITIAL_PLAYERS||1);assert([1,2].includes(initialPlayers));
const joinBetween=process.env.UFO_JOIN_BETWEEN==='1';
const expected=crypto.createHash('sha256').update(rom).digest('hex');
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.UFO_CHROMIUM,headless:true,args:['--no-sandbox','--mute-audio','--disable-dev-shm-usage','--disable-background-timer-throttling','--disable-renderer-backgrounding','--disable-backgrounding-occluded-windows']});
 const pages=[],contexts=[],events=[],errors=[];let heartbeat;
 const state=p=>p.evaluate(()=>ufoState());
 const log=async label=>{const states=await Promise.all(pages.map(state));events.push({label,states});console.log(label,JSON.stringify(states));return states;};
 async function tap(p,key){
  await p.locator('canvas').focus();const mask={s:256,a:1,ArrowDown:32,ArrowUp:16,ArrowLeft:64,ArrowRight:128,Enter:8}[key];
  await p.keyboard.down(key);await p.waitForFunction(({address,mask})=>(Module._web_read_sram(address)|(Module._web_read_sram(address+1)<<8))&mask,{address:syms.g_btn_cur,mask},{timeout:10000});
  await p.keyboard.up(key);await p.waitForFunction(({address,mask})=>!((Module._web_read_sram(address)|(Module._web_read_sram(address+1)<<8))&mask),{address:syms.g_btn_cur,mask},{timeout:10000});
 }
 async function install(p){await p.evaluate(({syms,sine})=>{
  window.ufoSymbols=syms;window.ufoSine=sine;window.ufoSocketEvents=[];
  const NativeWebSocket=window.WebSocket;
  window.WebSocket=class extends NativeWebSocket{
   constructor(...args){super(...args);this.addEventListener('close',e=>ufoSocketEvents.push({type:'close',code:e.code,reason:e.reason}));}
  };
  const b=a=>Module._web_read_sram(a),w=a=>b(a)|(b(a+1)<<8),signed=a=>{let n=w(a);return n&32768?n-65536:n;},d=a=>(b(a)|b(a+1)<<8|b(a+2)<<16|b(a+3)<<24);
  window.ufoState=()=>{
   const a=syms.g_series,n=syms.Network_workspace;
   return {renderFrames:w(syms.g_render_frames),renderMisses:w(syms.g_render_misses),renderMaxTicks:b(syms.g_render_max_ticks),buttons:w(syms.g_btn_cur),previousButtons:w(syms.g_btn_prev),state:w(syms.g_state),transport:w(syms.g_transport),frame:w(syms.g_network_frame),slot:b(syms.g_local_player_id),menu:b(syms.g_menu_sel),linkMenu:b(syms.g_link_menu_sel),net:b(n+77),error:b(n+78),mask:b(n+80),lobbyReady:b(n+81),op:b(n+83),held:b(n+85),pending:b(n+39),join:0,roundPhase:b(n+86),epoch:w(n+75),uart:Module._web_net_uart_debug(),backend:Module._web_net_state(),endpointFrame:Module._web_net_frame(),video:Module._main_web_frame_count(),active:b(a+20),humans:b(a+21),selection:b(a+22),difficulty:b(a+23),laps:b(a+24),round:b(a+25),phase:b(a+26),countdown:b(a+27),track:b(a+28),clock:w(a),done:b(a+45),ready:b(a+46),request:b(a+47),timer:b(a+51),waypoints:Array.from({length:4},(_,i)=>b(a+29+i)),lap:Array.from({length:4},(_,i)=>b(a+33+i)),place:Array.from({length:4},(_,i)=>b(a+37+i)),points:Array.from({length:4},(_,i)=>b(a+41+i)),total:Array.from({length:4},(_,i)=>w(a+4+i*2)),cars:Array.from({length:4},(_,i)=>{const p=syms.g_players+i*29;return {x:d(p)/256,y:d(p+4)/256,vx:signed(p+8),vy:signed(p+10),angle:b(p+23),radius:b(p+26)};})};
  };
  // Read the actual scanout buffer. WebGL's default framebuffer is cleared
  // after presentation, so canvas.toDataURL() alone can return a black image.
  window.ufoMenuVisible=()=>{if(w(syms.g_state)!==0)return false;for(let x=0;x<128;x++)if(!(b(syms.front_buffer+x)&1))return false;for(let y=0;y<8;y++)if(b(syms.front_buffer+y*128)!==255||b(syms.front_buffer+127+y*128)!==255)return false;return true;};
  window.ufoImage=()=>{const c=document.createElement('canvas');c.width=128;c.height=64;const ctx=c.getContext('2d'),im=ctx.createImageData(128,64);for(let y=0;y<64;y++)for(let x=0;x<128;x++){const on=b(syms.front_buffer+x+(y>>3)*128)&(1<<(y&7)),at=(y*128+x)*4;im.data[at]=im.data[at+1]=im.data[at+2]=on?255:0;im.data[at+3]=255;}ctx.putImageData(im,0,0);return c.toDataURL('image/png');};
  window.ufoMotionSent=[];window.ufoMotionSeen=[];window.ufoCheckpoints=[];window.ufoTransitions=[];window.ufoWire=[];window.ufoGaps=[];let previous='',lastTag=-1,wire=[],escape=false,previousWall=performance.now();
  function snapshot(){
   const s=ufoState();if(!s.active)return;
   const data=[];for(let i=0;i<116;i++)data.push(b(syms.g_players+i));
   for(let i=0;i<=46;i++)data.push(b(syms.g_series+i));data.push(b(syms.g_series+51));
   let hash=2166136261;for(const v of data)hash=Math.imul((hash^v)>>>0,16777619)>>>0;
   ufoCheckpoints.push({frame:s.frame,humans:s.humans,round:s.round,phase:s.phase,clock:s.clock,hash:hash.toString(16),done:s.done,points:s.points,place:s.place,total:s.total,lap:s.lap,data});
  }
  const original=Module.uzenetByte;
  Module.uzenetByte=value=>{
   if(value===126){
    if(wire.length>=4 && wire[0]===48){
     ufoWire.push({tag:wire[1],op:wire[2],args:wire.slice(3,-1),frame:w(syms.g_network_frame)});
     if(ufoWire.length>500)ufoWire.shift();
     if(wire[2]===25 && wire[1]!==lastTag){
      lastTag=wire[1];snapshot();const s=ufoState();
      if(wire.length===18 && wire[3]<4)ufoMotionSent.push({round:s.round,car:wire[3],key:wire.slice(3,17).join(',')});
      if(s.phase===3)for(let car=0;car<4;car++)if(car!==s.slot && (s.slot!==0 || (s.humans&(1<<car)))){
       const p=s.cars[car],v=[car];const put=n=>v.push(n&255,(n>>8)&255);
       put(Math.floor(p.x));put(Math.floor(p.y));put(p.vx);put(p.vy);v.push(p.angle,s.waypoints[car]|(s.lap[car]<<4));put(s.total[car]);v.push(0);
       ufoMotionSeen.push({round:s.round,car,key:v.join(',')});
      }
     }
    }
    wire=[];escape=false;
   }else if(value===125)escape=true;
   else {wire.push(escape?value^32:value);escape=false;}
   if(original)return original(value);
  };
  window.ufoInputChanges=[];window.ufoKeyEvents=[];let lastInput=-1;
  document.addEventListener("keydown",e=>{ufoKeyEvents.push({key:e.key,code:e.code,synthetic:!e.isTrusted,video:Module._main_web_frame_count()});if(ufoKeyEvents.length>100)ufoKeyEvents.shift();});
  window.ufoAuto=false;window.ufoA='s';window.ufoKeys=new Set();
  const keyInfo={a:['KeyA',65],s:['KeyS',83],ArrowLeft:['ArrowLeft',37],ArrowRight:['ArrowRight',39]};
  function key(key,down){const [code,n]=keyInfo[key];Module.canvas.dispatchEvent(new KeyboardEvent(down?'keydown':'keyup',{key,code,keyCode:n,which:n,bubbles:true,cancelable:true}));}
  window.ufoSetKeys=keys=>{const wanted=new Set(keys);for(const k of ufoKeys)if(!wanted.has(k))key(k,false);for(const k of wanted)if(!ufoKeys.has(k))key(k,true);ufoKeys=wanted;};
  window.ufoAutoTimer=setInterval(()=>{
   const now=performance.now();if(now-previousWall>200)ufoGaps.push({gap:now-previousWall,frame:w(syms.g_network_frame)});previousWall=now;
   const s=ufoState();if(s.buttons!==lastInput){ufoInputChanges.push({buttons:s.buttons,previousButtons:s.previousButtons,video:s.video,clock:s.clock,phase:s.phase,request:s.request,keys:[...ufoKeys]});lastInput=s.buttons;if(ufoInputChanges.length>100)ufoInputChanges.shift();}const transition=[s.state,s.round,s.phase,s.done,s.ready].join(':');
   if(transition!==previous){ufoTransitions.push(s);previous=transition;}
   if(!ufoAuto)return;
   if(!s.active || s.phase!==3 || s.done&(1<<s.slot)){ufoSetKeys([]);return;}
   const routes=[[[56,56],[440,56],[440,200],[56,200]],[[56,56],[248,56],[248,104],[440,104],[440,200],[56,200]],[[56,56],[440,56],[440,200],[296,200],[296,136],[184,136],[184,200],[56,200]]];
   const p=s.cars[s.slot],target=routes[s.track&3][s.waypoints[s.slot]];
   let tx=target[0],ty=target[1];if(s.track&4)tx=511-tx;
   const dx=tx-Math.floor((p.x*256+p.vx*12)/256),dy=ty-Math.floor((p.y*256+p.vy*12)/256);
   const c=ufoSine[(p.angle+64)&255],sn=ufoSine[p.angle],cross=c*dy-sn*dx,dot=c*dx+sn*dy;
   const keys=[];
   if(cross>768 || (dot<0 && cross>=0))keys.push('ArrowRight');
   if(cross< -768 || (dot<0 && cross<0))keys.push('ArrowLeft');
   let limit=320+s.difficulty*96;
   const distance=Math.abs(tx-Math.floor(p.x))+Math.abs(ty-Math.floor(p.y));
   if(distance<70 || dot<0 || cross>dot || -cross>dot)limit=210;
   if(Math.abs(p.vx)+Math.abs(p.vy)>limit)keys.push(ufoA==='s'?'a':'s');else if(dot>0)keys.push(ufoA);
   ufoSetKeys(keys);
  },12);
 },{syms,sine});}
 async function boot(i){
  const context=await browser.newContext({viewport:{width:1000,height:850}});contexts.push(context);const p=await context.newPage();pages.push(p);
  p.on('pageerror',e=>errors.push(e.message));await p.goto(PUBLIC_URL,{waitUntil:'domcontentloaded'});await p.waitForFunction(()=>window.Module?.ready,null,{timeout:60000});
  if(process.env.UFO_PUBLIC_LIBRARY==='0')await p.locator('#rom').setInputFiles({name:'UFORACE.UZE',mimeType:'application/octet-stream',buffer:rom});
  else{
   const response=await fetch(new URL('/api/roms/48/download',PUBLIC_URL));assert(response.ok);
   assert.equal(crypto.createHash('sha256').update(Buffer.from(await response.arrayBuffer())).digest('hex'),expected,'Published ROM/ELF mismatch');
   await p.locator('#gameLibrary option[value="48"]').waitFor({state:'attached'});await p.locator('#gameLibrary').selectOption('48');await p.locator('#loadGame').click();
  }
  await p.waitForTimeout(1600);await p.waitForFunction(()=>window.Module?.ready,null,{timeout:60000});await install(p);
  // Embedded SD payloads may enter the resident Game Loader first. Press its
  // A/program button, then verify the actual cartridge's menu border;
  // zero-initialized game SRAM alone does not prove that its code is running.
  for(let attempt=0;attempt<4 && !await p.evaluate(()=>ufoMenuVisible());attempt++){
   await p.locator('canvas').focus();await p.keyboard.down('s');
   const f=await p.evaluate(()=>Module._main_web_frame_count());
   await p.waitForFunction(f=>Module._main_web_frame_count()>=f+4,f,{timeout:10000});
   await p.keyboard.up('s');
   try{await p.waitForFunction(()=>ufoMenuVisible(),null,{timeout:15000});}catch(_){}
  }
  await p.waitForFunction(()=>ufoMenuVisible(),null,{timeout:30000});
  if(process.env.UFO_CAPTURE_SMOKE){const png=await p.evaluate(()=>ufoImage());fs.writeFileSync(path.join(OUT,'capture-smoke.png'),Buffer.from(png.split(',')[1],'base64'));return p;}
  if(process.env.UFO_INPUT_SMOKE){for(let n=0;n<3;n++){await tap(p,'ArrowDown');console.log('INPUT SMOKE',await state(p),await p.evaluate(()=>Module._web_uart_diagnostic()));}return p;}
  const aKey='s';await p.evaluate(k=>{ufoA=k;},aKey);
  await p.locator('#guest').click();await p.waitForFunction(()=>document.querySelector('#online').textContent==='Disconnect',null,{timeout:30000});
  const box=await p.locator('canvas').boundingBox();
  await p.locator('canvas').click({position:{x:box.width/2,y:box.height/2}});
  for(let n=0;n<3;n++)await tap(p,'ArrowDown');
  assert.equal((await state(p)).menu,3);await tap(p,aKey);assert.equal((await state(p)).state,1);
  await tap(p,'ArrowDown');assert.equal((await state(p)).linkMenu,1);await tap(p,aKey);
  await p.waitForFunction(()=>ufoState().active||ufoState().state===2||ufoState().error!==0,null,{timeout:45000});
  assert.equal((await state(p)).error,0,'Lobby connection error');console.log('boot',i,JSON.stringify(await state(p)));return p;
 }
 async function checks(){
  const data=(await Promise.all(pages.map(p=>p.evaluate(()=>JSON.stringify({sent:ufoMotionSent,seen:ufoMotionSeen}))))).map(JSON.parse);
  const sent=new Set(data.flatMap(d=>d.sent.map(v=>[v.round,v.car,v.key].join(':'))));
  let matched=0;const byPeer=[];
  for(let i=0;i<data.length;i++){
   const matches=data[i].seen.filter(v=>sent.has([v.round,v.car,v.key].join(':')));
   assert(matches.length>30,'Too few remote owner snapshots observed on player '+(i+1));
   for(let car=0;car<4;car++)if(car!==i)assert(matches.filter(v=>v.round===2&&v.car===car).length>10,'Remote car did not update in four-human race: '+i+'/'+car);
   byPeer.push(matches.length);matched+=matches.length;
  }
  console.log('REMOTE OWNER SNAPSHOTS MATCHED',matched,byPeer);return {matched,byPeer};
 }

 try{
  await boot(0);if(process.env.UFO_INPUT_SMOKE)return;if(process.env.UFO_CAPTURE_SMOKE){console.log('PASS scanout capture smoke');return;}
  heartbeat=setInterval(()=>log('LIVE').catch(()=>{}),10000);
  await pages[0].waitForFunction(()=>ufoState().active&&ufoState().humans===1,null,{timeout:45000});
  const host=pages[0];await log('solo host with three CPU seats');
  if(initialPlayers===2){await boot(1);for(const p of pages)await p.waitForFunction(()=>ufoState().active,null,{timeout:45000});await log('two humans connected before event setup');}
  if(process.env.UFO_CATALOG_SMOKE){
   const start=await host.evaluate(()=>ufoWire.find(v=>v.op===1));assert(start && start.args[18]===0x21 && start.args[19]===0 && start.args[20]===0);
   fs.writeFileSync(path.join(OUT,'result.json'),JSON.stringify({passed:true,profile:8,rom_sha256:expected,library_id:48,public_url:PUBLIC_URL,game_state_modified:false},null,2));
   console.log('PASS published catalog cartridge: exact SHA, profile 8 START, solo host with CPU seats');return;
  }
  const requestedLaps=Number(process.env.UFO_TEST_LAPS||3);assert([1,3,5].includes(requestedLaps));
  if(requestedLaps!==3){
   await tap(host,'ArrowDown');await tap(host,'ArrowDown');
   for(let i=0;i<(requestedLaps===1?2:1);i++)await tap(host,'ArrowRight');
   assert.equal((await state(host)).laps,requestedLaps);
  }
  await tap(host,await host.evaluate(()=>ufoA));assert.equal((await state(host)).state,9);
  await tap(host,await host.evaluate(()=>ufoA));
  for(const p of pages)await p.waitForFunction(()=>ufoState().state===11,null,{timeout:30000});
  for(const p of pages)await p.evaluate(()=>{ufoAuto=true;});
  const results=[],admissions=[];
  for(let round=0;round<3;round++){
   const count=pages.length,mask=(1<<count)-1;
   for(const p of pages)await tap(p,await p.evaluate(()=>ufoA));
   for(const p of pages)await p.waitForFunction(r=>ufoState().round===r&&ufoState().phase===3,round,{timeout:45000});
   await log('race '+(round+1)+' running');
   if(!joinBetween && round<2 && pages.length<4){
    const prior=pages.length, count=initialPlayers===2?2:round===0?1:2;
    for(let i=0;i<count;i++)await boot(prior+i);
    for(let i=prior;i<pages.length;i++)await pages[i].evaluate(()=>{ufoAuto=true;});
    await host.waitForTimeout(2000);
    const waiting=await log('late joiners waiting during race '+(round+1));
    assert.equal(waiting[0].humans,mask,'Racing roster must remain unchanged');
    for(let i=prior;i<pages.length;i++)assert.equal(waiting[i].active,0,'Newcomer must wait during a race');
   }
   for(const p of pages.slice(0,count))await p.waitForFunction(r=>ufoState().round===r&&ufoState().state===13 || !ufoState().active,round,{timeout:900000});
   assert((await state(host)).active,'Host left match: '+await host.locator('#networkStatus').textContent());
   const rows=(await log('race '+(round+1)+' results')).slice(0,count);
   for(const row of rows){assert.equal(row.humans,mask);assert.deepEqual(row.points,rows[0].points);assert.deepEqual(row.place,rows[0].place);assert.deepEqual(row.total,rows[0].total);}
   assert.equal(rows[0].done,15,'All four drivers must finish normally');
   assert.equal(rows[0].points.reduce((a,b)=>a+b,0),22*(round+1));
   for(let i=0;i<4;i++)assert.equal(rows[0].points[i],(results.at(-1)?.points[i]||0)+[10,6,4,2][rows[0].place[i]-1]);
   for(const row of rows)assert.equal(row.lap[row.slot],requestedLaps,'Each human owner must finish every lap');
   for(const row of rows){assert(row.renderFrames>1000,'Too few measured frames');assert.equal(row.renderMisses,0,'A full update/render/display missed the next scanout on player '+(row.slot+1));}
   results.push(rows[0]);
   if(joinBetween && round===0){
    assert.equal(count,2);assert.equal(rows[0].humans,3);
    await boot(2);await boot(3);
    for(const p of pages.slice(2))await p.waitForFunction(()=>ufoState().net===5&&ufoState().backend===4,null,{timeout:45000});
    for(const p of pages.slice(2))await p.evaluate(()=>{ufoAuto=true;});
    const waiting=await log('two newcomers connected between races');
    for(const row of waiting.slice(2)){assert.equal(row.active,0);assert.equal(row.error,0);}
    for(const row of waiting.slice(0,2)){assert.equal(row.phase,4);assert.equal(row.humans,3);assert.deepEqual(row.points,rows[0].points);}
   }
   for(let i=0;i<count;i++){const png=await pages[i].evaluate(()=>ufoImage());fs.writeFileSync(path.join(OUT,`race-${round+1}-player-${i+1}.png`),Buffer.from(png.split(',')[1],'base64'));}
   for(const p of pages.slice(0,count))await p.waitForFunction(()=>ufoState().timer===0);
   for(const p of pages.slice(0,count))await tap(p,await p.evaluate(()=>ufoA));
   if(round<2){
    const nextMask=(1<<pages.length)-1;
    for(const p of pages)await p.waitForFunction(({round,mask})=>ufoState().round===round&&ufoState().state===11&&ufoState().humans===mask,{round:round+1,mask:nextMask},{timeout:45000});
    const joined=await log('CPU slots inherited before race '+(round+2));
    for(const row of joined){assert.deepEqual(row.points,rows[0].points);assert.equal(row.error,0);}
    if(nextMask!==mask)admissions.push({after_race:round+1,human_mask:nextMask,points:rows[0].points});
   }
  }
  for(const p of pages)await p.waitForFunction(()=>ufoState().phase===0&&[8,10].includes(ufoState().state),null,{timeout:30000});
  const matching=await checks();await log('new event after GP');assert.equal(errors.length,0,errors.join('\n'));
  await tap(host,await host.evaluate(()=>ufoA));await tap(host,await host.evaluate(()=>ufoA));
  for(const p of pages)await p.waitForFunction(()=>ufoState().state===11&&ufoState().round===0,null,{timeout:45000});
  const fresh=await log('new event reset points');for(const row of fresh)assert.deepEqual(row.points,[0,0,0,0]);
  const report={passed:true,profile:8,simulation:'owner state',snapshot_bytes:14,firmware_changes_required:false,render_deadlines:'all observed complete GP frames met next scanout',public_url:PUBLIC_URL,rom_sha256:expected,players:4,race_laps:requestedLaps,initial_players:initialPlayers,join_timing:joinBetween?'between races':'during races',admissions,human_mask:15,races:results,matching_remote_snapshots:matching.matched,remote_snapshots_by_peer:matching.byPeer,input_method:'ordinary controller events, read-only SRAM diagnostics',game_state_modified:false};
  fs.writeFileSync(path.join(OUT,'result.json'),JSON.stringify(report,null,2));console.log('PASS profile 8 public GP: two/four AVR owners, pending joins wait during races, inherited CPU points, host results agree, remote snapshots verified, all races and next-event point reset');
 }finally{
  clearInterval(heartbeat);fs.writeFileSync(path.join(OUT,'events.json'),JSON.stringify(events,null,2));
  for(let i=0;i<pages.length;i++)try{
   const dump=await pages[i].evaluate(()=>JSON.stringify({state:ufoState(),network:document.querySelector('#networkStatus')?.textContent,sockets:ufoSocketEvents,transitions:ufoTransitions,wire:ufoWire,checkpoints:ufoCheckpoints,motionSent:ufoMotionSent,motionSeen:ufoMotionSeen,inputChanges:ufoInputChanges,keyEvents:ufoKeyEvents,gaps:ufoGaps}));fs.writeFileSync(path.join(OUT,`player-${i+1}.json`),dump);const png=await pages[i].evaluate(()=>ufoImage());fs.writeFileSync(path.join(OUT,`final-${i+1}.png`),Buffer.from(png.split(',')[1],'base64'));
  }catch(_){}for(let i=0;i<pages.length;i++)try{await pages[i].screenshot({path:path.join(OUT,`browser-${i+1}.png`)});}catch(_){}await browser.close();
 }
})().catch(e=>{console.error(e);process.exitCode=1;});
