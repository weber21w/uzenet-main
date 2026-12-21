/* Exercise the public script through real escaped, CRC-protected UART records. */
const fs = require('node:fs');
const vm = require('node:vm');
const assert = require('node:assert/strict');
const script = fs.readFileSync(process.argv[2], 'utf8');
let checks = 0, now = 1000;
const timers = [];
const events = {}, nodes = {};
for (const id of ['online','guest','networkStatus','rom'])
  nodes[id] = {textContent:'', addEventListener:(name,fn)=>events[id+':'+name]=fn};
const Module = {_web_uart_connect:()=>{}, _web_uart_push:()=>true,
  canvas:{focus:()=>{}}, _web_net_receive:()=>true, _web_net_tick:()=>{}};
let ws;
class Socket {
  constructor() {ws=this;this.bufferedAmount=0;}
  send() {}
  close() {}
}
vm.runInNewContext(script, {Module, Uint8Array, TextDecoder, HEAPU8:new Uint8Array(1024),
  document:{getElementById:id=>nodes[id],addEventListener:(name,fn)=>events[name]=fn},
  window:{addEventListener:()=>{}}, fetch:async()=>({ok:true,json:async()=>({csrf_token:'fixture',browser_guests:true})}),
  location:{protocol:'https:',host:'localhost'},WebSocket:Socket,
  setInterval:(fn,ms)=>{if(ms===1000)timers.push(fn);},setTimeout:()=>{},clearTimeout:()=>{},Date:{now:()=>now}});

let tag=0;
function record(bytes) {
  let crc=0;
  for(const value of bytes) {
    crc^=value;
    for(let i=0;i<8;i++) crc=((crc<<1)^(crc&128?7:0))&255;
  }
  return [126,...[...bytes,crc].flatMap(v=>v===125||v===126?[125,v^32]:[v]),126];
}
function request(op,body=[]) {
  tag=(tag+1)&255;
  record([0x30,tag,op,...body]).forEach(Module.uzenetByte);
}
function reply(result,body=[],replyTag=tag) {
  record([0xb1,replyTag,result,...body]).forEach(Module.uzenetReply);
}
function status(pattern) {assert.match(nodes.networkStatus.textContent,pattern);checks++;}
const room=Array.from(Buffer.from('GAUNTLET'));
const matchWaiting=[1,1,2,0,0,0,0];
const matchJoining=[1,3,2,0,0,0,0];

(async()=>{
  events['uzenet-rom-change']({detail:{roomRomId:'GAUNTLET'}});
  await events['online:click']();
  ws.onmessage({data:JSON.stringify({status:'connected',protocol:'packets-v1',reset:true,player:'Fixture'})});
  request(28,[1,32]);reply(0x80);status(/connecting to the game service/);
  request(26);reply(0x80,[2,16,0,0]);status(/connecting to the game service/);
  request(1,[...room,...Array(13).fill(0)]);reply(0x80,matchWaiting);
  status(/waiting for another player/);
  request(3,[128,0]);reply(0x80,[128,0,0,0]);status(/waiting for another player/);
  request(2);reply(0x80,matchJoining);status(/Synchronizing/);
  request(3,[128,0]);reply(8,[1]);status(/Synchronizing/);
  request(26,[254,255,0,0]);reply(0x80);status(/Synchronizing/);
  request(22,[254]);reply(0);status(/Synchronizing/);reply(0xc0);status(/two-player match connected/);
  request(3,[128,0]);reply(0x80,[0,0,0,0]);status(/two-player match connected/);
  request(3,[128,0]);reply(0);now+=1000;timers.forEach(fn=>fn());status(/two-player match connected/);
  request(3,[128,0]);reply(0);now+=10001;timers.forEach(fn=>fn());status(/waiting for player input/);
  reply(0);timers.forEach(fn=>fn());status(/waiting for player input/);
  reply(0x80,[0,0,0,0]);status(/two-player match connected/);
  reply(0x10,[4],tag-1);status(/two-player match connected/); // Ignore stale replies.
  reply(0x10,[4]);status(/UzeNet E4:.*server or peer connection failed/);
  request(3,[128,0]);reply(0x80,[0,0,0,0]);status(/UzeNet E4:/);
  request(1,[...room,...Array(13).fill(0)]);reply(0x80,matchJoining);status(/Synchronizing/);
  Module.uzenetReset();status(/Leaving the previous match/);
  ws.onmessage({data:JSON.stringify({status:'reset'})});
  request(1,[...room,...Array(13).fill(0)]);reply(0x80,matchWaiting);status(/waiting for another player/);
  // Unknown/generic games preserve their existing status behavior.
  events['uzenet-rom-change']({detail:{roomRomId:'FIXTURE1'}});
  await events['online:click']();
  ws.onmessage({data:JSON.stringify({status:'connected',protocol:'packets-v1',reset:true,player:'Fixture'})});
  request(1,Array.from(Buffer.from('FIXTURE1')));reply(0x80);status(/match connected/);
  // Escaped tag and payload plus a bad CRC must not manufacture a connection.
  events['uzenet-rom-change']({detail:{roomRomId:'GAUNTLET'}});
  await events['online:click']();
  ws.onmessage({data:JSON.stringify({status:'connected',protocol:'packets-v1',reset:true,player:'Fixture'})});
  tag=125;request(1,[...room,...Array(13).fill(0)]);reply(0x80,matchWaiting);status(/waiting for another player/);
  request(22,[254]);
  const bad=record([0xb1,tag,0x80]);bad[bad.length-2]^=1;bad.forEach(Module.uzenetReply);
  status(/waiting for another player/);
  reply(0x80);status(/two-player match connected/);
  console.log(JSON.stringify({passed:true,checks,gauntlet_waiting_sync_match_errors:true,other_games_preserved:true}));
})().catch(error=>{console.error(error);process.exitCode=1;});
