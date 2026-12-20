const fs=require('fs'),vm=require('vm'),assert=require('assert');
const elements={};
for(const id of ['online','guest','networkStatus','rom']) elements[id]={hidden:true,disabled:false,textContent:'',events:{},addEventListener(e,f){this.events[e]=f;}};
let ticks=[],ws,pushed=[],mode,restarted=0;
class Socket{constructor(url){ws=this;this.url=url;this.bufferedAmount=0;this.sent=[];}send(data){this.sent.push(data);}close(){}}
const events={};
const context={document:{getElementById:id=>elements[id],addEventListener:(name,handler)=>events[name]=handler},
 Module:{_web_uart_connect(){},_web_uart_radio:v=>mode=v,_web_net_receive(){},_web_uart_push:b=>{pushed.push(b);return 1;},_main_web_restart_radio:()=>{restarted++;return 1;},canvas:{focus(){}}},
 fetch:async path=>({ok:true,json:async()=>path==='/api/config'?{browser_guests:true}:{csrf_token:'test'}}),WebSocket:Socket,
 location:{protocol:'https:',host:'localhost',hostname:'localhost'},window:{addEventListener(){}},setInterval:f=>ticks.push(f),setTimeout:()=>0,clearTimeout(){},Date,Uint8Array,TextDecoder,console};
vm.runInNewContext(fs.readFileSync(__dirname+'/../uzenet-site/try/uzenet-options-20261214.js','utf8'),context);
(async()=>{
 events['uzenet-rom-change']({detail:{roomRomId:'UZCHESS1'}});
 await elements.guest.events.click();ws.onopen();
 assert.equal(mode,1);assert.equal(JSON.parse(ws.sent[0]).protocol,'lichess-v1');
 assert.equal(JSON.parse(ws.sent[0]).guest,true);
 assert.equal(ws.url,'wss://localhost/browser/ws');
 ws.onmessage({data:JSON.stringify({status:'connected',protocol:'lichess-v1',player:'GuestChess'})});
 assert.equal(restarted,0);
 assert.match(elements.networkStatus.textContent,/Lichess is online.*START/);
 context.Module.uzenetByte(0x37);ticks.forEach(f=>f());
 assert.deepEqual(Array.from(ws.sent.at(-1)),[0x37]);
 ws.onmessage({data:new Uint8Array([0x38]).buffer});assert.deepEqual(pushed,[0x38]);
 const rom=new Uint8Array(32);rom.set(Buffer.from('UZROMID1UZCHESS1'),8);
 await elements.rom.events.change({target:{files:[{slice:()=>({arrayBuffer:async()=>rom.buffer})}]}});
 assert.deepEqual(Array.from(ws.sent.at(-1)),[0xf6,1,0x0a],'ROM change cancels before closing');
 await elements.online.events.click();ws.onopen();
 assert.equal(JSON.parse(ws.sent[0]).protocol,'lichess-v1');
 assert.equal(JSON.parse(ws.sent[0]).csrf,'test');
 console.log('PASS: library/upload Lichess, guest/personal login, raw UART, no Radio restart');
})().catch(e=>{console.error(e);process.exit(1);});
