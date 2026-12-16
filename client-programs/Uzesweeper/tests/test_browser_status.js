/* Exercise the shipped browser status observer without network or accounts. */
const fs=require('node:fs'),vm=require('node:vm'),path=require('node:path'),assert=require('node:assert/strict');
const source=process.env.UZSW_STATUS_SCRIPT||path.join(__dirname,'../browser/uzenet-status-20261216.js');
function fixture(){
 const elements={},events={};for(const id of ['online','guest','networkStatus','rom'])elements[id]={hidden:false,disabled:false,textContent:'',addEventListener(name,fn){(this.events??={})[name]=fn;}};
 let socket;class Socket{constructor(){socket=this;this.bufferedAmount=0;}send(){}close(){}}
 const Module={_web_net_receive(){return 1;},_web_net_tick(){},_web_uart_connect(){},canvas:{focus(){}}};
 const context={Module,document:{getElementById:id=>elements[id],addEventListener:(name,fn)=>events[name]=fn},window:{addEventListener(){}},location:{protocol:'https:',host:'uzenet.test',hostname:'uzenet.test'},fetch:async()=>({ok:true,json:async()=>({browser_guests:true})}),WebSocket:Socket,setInterval(){},setTimeout(){return 0;},clearTimeout(){},Date,Uint8Array,console};
 vm.runInNewContext(fs.readFileSync(source,'utf8'),context);
 function packet(body){let crc=0;for(const b of body){crc^=b;for(let i=0;i<8;i++)crc=((crc<<1)^(crc&128?7:0))&255;}return [126,...[...body,crc].flatMap(b=>b===125||b===126?[125,b^32]:[b]),126];}
 const tx=body=>packet(body).forEach(Module.uzenetByte),rx=body=>packet(body).forEach(Module.uzenetReply);
 const start=(id='UZSWPR01')=>tx([48,1,1,...Buffer.from(id),...Array(14).fill(0)]);
 const run=tag=>{tx([48,tag,3,0,0]);rx([177,tag,128,0,0,0,0]);};
 return {async connect(){await elements.guest.events.click();socket.onopen();socket.onmessage({data:JSON.stringify({status:'connected',protocol:'packets-v1',reset:true,player:'Test'})});},tx,rx,start,run,text:()=>elements.networkStatus.textContent};
}
(async()=>{
 const f=fixture();await f.connect();f.start();f.run(2);
 // Duplicate settings replies cannot make startup failure look recoverable.
 f.rx([177,2,128,0,0,0,0]);f.rx([177,2,128,0,0,0,0]);f.tx([48,3,3,0,0]);f.rx([177,3,16,3]);assert.match(f.text(),/E3/);f.run(4);assert.match(f.text(),/E3/);
 f.start();f.run(2);f.run(3);f.run(4);f.tx([48,5,3,0,128]);f.rx([177,5,16,3]);assert.match(f.text(),/restoring connection/);assert.doesNotMatch(f.text(),/E3/);
 f.tx([48,6,3,0,128]);f.rx([177,6,16|64,3]);assert.match(f.text(),/restoring connection/);f.run(7);assert.match(f.text(),/Online - match connected/);
 const restored=f.text();f.rx([177,6,16,3]);assert.equal(f.text(),restored,'stale NOT_READY must not restore the warning');
 // Other errors remain latched even if success follows.
 f.tx([48,8,3,0,128]);f.rx([177,8,16,9]);assert.match(f.text(),/E9/);f.run(9);assert.match(f.text(),/E9/);
 f.start('OTHERGM1');f.run(2);f.run(3);f.run(4);f.tx([48,5,3,0,128]);f.rx([177,5,16,3]);assert.match(f.text(),/E3/);f.run(6);assert.match(f.text(),/E3/);
 f.start();f.run(2);f.run(3);f.run(4);f.tx([48,5,3,0,128]);f.rx([177,5,16|32,3]);assert.match(f.text(),/E3/,'unsupported error flags retain normal failure handling');
 f.start();f.rx([177,1,16,3]);assert.match(f.text(),/E3/,'START failures are not recoverable EXCHANGE replies');
 console.log('PASS: established Uzesweeper NOT_READY recovers on RUN; stale replies, startup, duplicate settings, other games and terminal errors stay correct');
})().catch(e=>{console.error(e);process.exitCode=1;});
