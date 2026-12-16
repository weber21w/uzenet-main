/* Explicit live integration test: 2 or 4 browsers, real ROM and public Room.
 * Creates temporary guest sessions. No credentials/tokens are logged. */
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict'),cp=require('node:child_process');
const {chromium}=require('playwright');
const ROOT=path.resolve(__dirname,'..'),OUT=process.env.BONE_PUBLIC_OUTPUT||'/tmp/bone-public-test';fs.mkdirSync(OUT,{recursive:true});
const PLAYERS=Number(process.env.BONE_PUBLIC_PLAYERS||2);assert([2,4].includes(PLAYERS),'BONE_PUBLIC_PLAYERS must be 2 or 4');
const FULL_MASK=(1<<PLAYERS)-1;
const DEPARTURES=process.env.BONE_PUBLIC_DEPARTURES?process.env.BONE_PUBLIC_DEPARTURES.split(',').map(Number):process.env.BONE_PUBLIC_HOST_ONLY?[0]:[...Array.from({length:PLAYERS-1},(_,i)=>PLAYERS-1-i),0];
assert(DEPARTURES.length&&DEPARTURES.every(n=>Number.isInteger(n)&&n>=0&&n<PLAYERS));
const ABSENT_TICKS=Number(process.env.BONE_PUBLIC_ABSENT_TICKS||30);
const syms={};for(const line of cp.execFileSync('avr-nm',['-S',path.join(ROOT,'default/BoneShakers.elf')],{encoding:'utf8'}).split('\n')){const v=line.trim().split(/\s+/);if(v.length>=3)syms[v.at(-1)]=parseInt(v[0],16)&65535;}
const dis=cp.execFileSync('avr-objdump',['-d',path.join(ROOT,'default/BoneShakers.elf')],{encoding:'utf8'});
const getters={};for(const name of ['Status','LocalPlayer','HostPlayer','HumanMask','Joining']){const m=dis.match(new RegExp('<BoneNet_'+name+'>:\\n([\\s\\S]*?)(?=\\n\\n)'));const a=m&&m[1].match(/lds\s+r\d+,\s*0x([0-9A-Fa-f]+)/);assert(a,name);getters[name]=parseInt(a[1],16);}
const ranges={};for(const name of ['raceStats','playerPositions','boneShots','skullMines','weaponPickupRespawn','battleBalloons','battlePopTimer']){const line=cp.execFileSync('avr-nm',['-S',path.join(ROOT,'default/BoneShakers.elf')],{encoding:'utf8'}).split('\n').find(l=>l.endsWith(' '+name));ranges[name]=[syms[name],parseInt(line.trim().split(/\s+/)[1],16)];}
const rom=fs.readFileSync(path.join(ROOT,'dist/BONESHKR.UZE'));
(async()=>{
 if(process.env.BONE_PUBLIC_LIBRARY){
  const response=await fetch(new URL('/api/roms/39/download',process.env.BONE_PUBLIC_URL||'https://uzenet.us/try/'));assert(response.ok);
  assert.deepEqual(Buffer.from(await response.arrayBuffer()),rom,'Published ROM must match the local ELF used to inspect game state');
 }
 const browser=await chromium.launch({headless:true,args:['--no-sandbox','--mute-audio','--disable-dev-shm-usage','--disable-background-timer-throttling','--disable-renderer-backgrounding','--disable-backgrounding-occluded-windows']});
 const pages=[],contexts=[],errors=[],events=[];let closes=0;
 const state=p=>p.evaluate(()=>readBoneState());
 async function tap(p,key){await p.locator('canvas').click({position:{x:200,y:180}});await p.keyboard.press(key,{delay:300});await p.waitForTimeout(180);}
 async function boot(){
  const context=await browser.newContext({viewport:{width:1100,height:850}});contexts.push(context);const p=await context.newPage();pages.push(p);
  p.on('pageerror',e=>errors.push(String(e)));p.on('websocket',ws=>ws.on('close',()=>closes++));
  await p.goto(process.env.BONE_PUBLIC_URL||'https://uzenet.us/try/',{waitUntil:'domcontentloaded'});await p.waitForFunction(()=>window.Module?.ready,null,{timeout:60000});
  await p.evaluate(({syms,getters,ranges})=>{
   window.readBoneState=()=>{const b=a=>Module._web_read_sram(a),w=a=>b(a)|(b(a+1)<<8),signed=a=>{let v=w(a);return v>=32768?v-65536:v;};return {state:w(syms.gameState),race:w(syms.raceTimer),frame:w(syms.linkFrame),online:b(syms.onlineMode),slot:b(syms.localPlayerId),net:b(getters.Status),local:b(getters.LocalPlayer),host:b(getters.HostPlayer),humans:b(getters.HumanMask),joining:b(getters.Joining),error:b(getters.Status+7),quit:b(syms.linkQuitRequested),paused:b(syms.pauseMenuActive),request:Array.from({length:5},(_,i)=>b(syms.Network_workspace+42+i)),title:b(syms.titleSelection),menu:b(syms.multiplayerSelection),player:Module.uzenetPlayerName||'',cars:Array.from({length:4},(_,i)=>({x:signed(syms.players+31*i),z:signed(syms.players+31*i+2),speed:b(syms.players+31*i+11)}))};};
   window.boneCheckpoints=[];
   window.bonePackets=[];
   window.boneTransitions=[];window.boneGranted=[];let previousState=-1;
   const trace=(direction,p)=>{if(!p||p.length<48)return;const n=p[4];if(![3,0x84,0x85,0x86,11,12,0x8a,0x8b,0x8c].includes(n))return;bonePackets.push({direction,type:n,peer:p[5],sender:p[22],id:(p[18]|p[19]<<8|p[20]<<16|p[21]<<24)>>>0,channel:p[24],total:p[25],offset:p[26],count:p[27],epoch:p[30]|p[31]<<8,...([3,0x84].includes(n)?{inputs:Array.from(p.slice(24,32))}:{})});if(bonePackets.length>4000)bonePackets.shift();};
   const send=Module.uzenetPacket;Module.uzenetPacket=(kind,bytes)=>{if(kind===2)trace('out',bytes);return send(kind,bytes);};
   const receive=Module._web_net_receive;Module._web_net_receive=(kind,n)=>{if(kind===2)trace('in',HEAPU8.slice(Module._web_net_buffer(),Module._web_net_buffer()+n));return receive(kind,n);};
   setInterval(()=>{const s=readBoneState(),b=a=>Module._web_read_sram(a),reply=Array.from({length:11},(_,i)=>b(syms.Network_workspace+i));if(s.state!==previousState){boneTransitions.push({...s,reply,quit:b(syms.linkQuitRequested)});previousState=s.state;}if(b(getters.Status+6)&&[4,6,8,10].some(i=>reply[i]&1)){boneGranted.push({frame:s.frame,reply,quit:b(syms.linkQuitRequested)});if(boneGranted.length>30)boneGranted.shift();}if(s.state!==7||s.joining||!s.online)return;let h=2166136261;const add=v=>{h=Math.imul((h^v)>>>0,16777619)>>>0;};for(let i=0;i<4;i++)for(let j=0;j<31;j++)if(j<13||j>=18)add(b(syms.players+31*i+j));for(const [a,n] of Object.values(ranges))for(let i=0;i<n;i++)add(b(a+i));add(s.race&255);add(s.race>>8);const key=s.frame+':'+s.humans+':'+h.toString(16);if(boneCheckpoints.at(-1)!==key)boneCheckpoints.push(key);if(boneCheckpoints.length>2000)boneCheckpoints.shift();},12);
  },{syms,getters,ranges});
  if(process.env.BONE_PUBLIC_LIBRARY){
   await p.locator('#gameLibrary option[value="39"]').waitFor({state:'attached'});await p.locator('#gameLibrary').selectOption('39');await p.locator('#loadGame').click();
  }else await p.locator('#rom').setInputFiles({name:'BONESHKR.UZE',mimeType:'application/octet-stream',buffer:rom});
  await p.waitForFunction(()=>readBoneState().state===0&&readBoneState().cars[0].x!==0,null,{timeout:20000});
  await p.locator('#guest').click();await p.waitForFunction(()=>document.querySelector('#online').textContent==='Disconnect',null,{timeout:30000});
  return p;
 }
 async function enter(p,course=false){
  let s=await state(p);if(s.state===15){await tap(p,'Enter');await p.waitForFunction(()=>[0,1].includes(readBoneState().state));s=await state(p);}
  if(s.state===0){
   for(let i=0;i<5&&(await state(p)).title!==3;i++)await tap(p,'ArrowUp');
   assert.equal((await state(p)).title,3);await tap(p,'Enter');await p.waitForFunction(()=>readBoneState().state===1);
  }else assert.equal(s.state,1,'Join begins at title or multiplayer menu');
  if((await state(p)).menu!==1)await tap(p,'ArrowDown');await tap(p,'Enter');
  if(course){await p.waitForFunction(()=>readBoneState().state===3,null,{timeout:20000});await tap(p,'Enter');}
  await p.waitForFunction(()=>readBoneState().state===7||readBoneState().state===15,null,{timeout:60000});assert.equal((await state(p)).state,7);
 }
 async function waitRoster(p,humans,host){await p.waitForFunction(({humans,host})=>{const s=readBoneState();return s.state===7&&s.humans===humans&&s.host===host&&!s.joining;},{humans,host},{timeout:20000});}
 async function advance(p,ticks){const before=await state(p);await p.waitForFunction(min=>{const s=readBoneState();return s.race>=min||![7,8].includes(s.state);},before.race+ticks,{timeout:60000});const after=await state(p);assert.equal(after.state,7,'Active survivor left race: '+JSON.stringify(after));return after;}
 function record(label,s){events.push({label,...s});console.log(label,JSON.stringify(s));}
 async function reconnect(p){await p.locator('#guest').click();await p.waitForFunction(()=>document.querySelector('#online').textContent==='Disconnect',null,{timeout:30000});await enter(p);}
 const checkpoints=[];
 const heartbeat=setInterval(async()=>{try{console.log('LIVE',JSON.stringify(await Promise.all(pages.map(state))));}catch(_){}},10000);
 async function synchronized(active,mask,label){
  const start=(await state(active[0])).frame;await advance(active[0],20);
  const checks=await Promise.all(active.map(p=>p.evaluate(()=>boneCheckpoints)));
  const sets=checks.slice(1).map(c=>new Set(c));const common=checks[0].filter(k=>+k.split(':')[0]>start&&+k.split(':')[1]===mask&&sets.every(s=>s.has(k)));
  assert(common.length>=3,label+': matching world checkpoints across '+active.length+' browsers: '+common.length);
  checkpoints.push({label,players:active.length,mask,matching:common.slice(-8)});console.log('SYNC',label,common.length,common.slice(-3).join(' '));
 }
 try{
  const host=await boot();await enter(host,true);await host.keyboard.down('a');await host.keyboard.down('ArrowLeft');await advance(host,35);await host.keyboard.up('a');await host.keyboard.up('ArrowLeft');record('solo',await state(host));
  for(let slot=1;slot<PLAYERS;slot++){
   const p=await boot();await enter(p);for(const peer of pages)await waitRoster(peer,(1<<(slot+1))-1,0);
   assert.equal((await state(p)).slot,slot);record('player '+slot+' joined',await state(p));
  }
  const names=await Promise.all(pages.map(async(p,i)=>{const s=await state(p);assert.equal(s.slot,i);return s.player;}));
  assert.equal(new Set(names).size,PLAYERS);await synchronized(pages,FULL_MASK,'initial full room');
  let currentHost=0;
  for(const slot of DEPARTURES){
   const departing=pages[slot],survivors=pages.filter((_,i)=>i!==slot),mask=FULL_MASK&~(1<<slot);
   const before=await state(survivors[0]);await departing.locator('#online').click();
   if(slot===currentHost)currentHost=pages.findIndex((_,i)=>i!==slot);
   for(const p of survivors)await waitRoster(p,mask,currentHost);
   const continuing=await advance(survivors[0],ABSENT_TICKS);assert(continuing.race>before.race);record('player '+slot+' disconnected; AI seat; host '+currentHost,continuing);
   await synchronized(survivors,mask,'player '+slot+' absent');
   await departing.waitForFunction(()=>readBoneState().state===15,null,{timeout:16000});await reconnect(departing);
   for(const p of pages)await waitRoster(p,FULL_MASK,currentHost);
   for(let i=0;i<pages.length;i++){const s=await state(pages[i]);assert.equal(s.slot,i);assert.equal(s.player,names[i]);assert(s.race>=continuing.race,'Race did not restart');}
   record('player '+slot+' reclaimed original car',await state(departing));await synchronized(pages,FULL_MASK,'player '+slot+' rejoined');
  }
  for(let i=0;i<pages.length;i++)await pages[i].screenshot({path:path.join(OUT,`race-${i+1}.png`)});
  assert(closes>=DEPARTURES.length);assert.equal(errors.length,0,errors.join('\n'));
  const result={passed:true,players:PLAYERS,tested_slots:DEPARTURES,url:process.env.BONE_PUBLIC_URL||'https://uzenet.us/try/',websocket_disconnects:closes,events,checkpoints,rom_sha256:require('node:crypto').createHash('sha256').update(rom).digest('hex')};
  fs.writeFileSync(path.join(OUT,'result.json'),JSON.stringify(result,null,2));console.log('PASS public Room/web emulator: '+DEPARTURES.length+' real WebSocket closes, AI seats, original guest identities/seats reclaimed, host migration and matching physics');
 }finally{
  clearInterval(heartbeat);
  fs.writeFileSync(path.join(OUT,'events.json'),JSON.stringify({players:PLAYERS,events,checkpoints},null,2));
  for(let i=0;i<pages.length;i++){try{console.log('final browser state',JSON.stringify(await state(pages[i])));fs.writeFileSync(path.join(OUT,`packets-${i+1}.json`),JSON.stringify(await pages[i].evaluate(()=>bonePackets)));fs.writeFileSync(path.join(OUT,`transitions-${i+1}.json`),JSON.stringify(await pages[i].evaluate(()=>({states:boneTransitions,granted:boneGranted}))));await pages[i].screenshot({path:path.join(OUT,`final-${i+1}.png`)});}catch(_) {}}
  await browser.close();
 }
})().catch(e=>{console.error(e);process.exitCode=1;});
