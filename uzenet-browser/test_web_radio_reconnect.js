const fs=require('fs'),vm=require('vm'),assert=require('assert');
(async()=>{
 const elements={},events={},timers=new Map();let next=0,restarts=0;
 const el=id=>elements[id]??=( {textContent:'',hidden:false,disabled:false,addEventListener:(ev,fn)=>{events[id+':'+ev]=fn;},focus:()=>{}} );
 class WS{static all=[];constructor(){WS.all.push(this);this.bufferedAmount=0;}send(v){this.sent=v;}close(){this.closed=true;}}
 const context={Module:{ready:true,_web_uart_radio:()=>{},_web_uart_connect:()=>{},_main_web_restart_radio:()=>++restarts,canvas:{focus:()=>{}}},document:{getElementById:el,addEventListener:(e,f)=>events[e]=f},window:{addEventListener:()=>{}},fetch:async()=>({ok:true,json:async()=>({browser_guests:true,csrf_token:'test'})}),location:{protocol:'https:',host:'example.invalid'},WebSocket:WS,setInterval:()=>{},setTimeout:(fn,ms)=>{timers.set(++next,{fn,ms});return next;},clearTimeout:id=>timers.delete(id),Uint8Array,TextDecoder,Date,console};
 vm.runInNewContext(fs.readFileSync(require('path').join(__dirname,'../uzenet-site/try/uzenet.js'),'utf8'),context);
 events['uzenet-rom-change']({detail:{roomRomId:'UZRADIO1'}});await events['guest:click']();let ws=WS.all.at(-1);ws.onopen();assert.equal(JSON.parse(ws.sent).guest,true);
 ws.onmessage({data:JSON.stringify({status:'connected',protocol:'radio-v1',player:'Guest'})});assert.equal(restarts,1);
 ws.onclose({code:1006,reason:''});assert.equal(timers.size,1);let t=[...timers.values()][0];assert.equal(t.ms,2000);timers.clear();await t.fn();ws=WS.all.at(-1);ws.onopen();assert.equal(JSON.parse(ws.sent).guest,true);
 ws.onmessage({data:JSON.stringify({status:'connected',protocol:'radio-v1',player:'Guest'})});assert.equal(restarts,2);
 ws.onclose({code:1008,reason:'policy'});assert.equal(timers.size,0);
 await events['guest:click']();ws=WS.all.at(-1);ws.onmessage({data:JSON.stringify({status:'connected',protocol:'radio-v1',player:'Guest'})});ws.onclose({code:1006,reason:''});assert.equal(timers.size,1);
 events['uzenet-rom-change']({detail:{roomRomId:'OTHERROM'}});assert.equal(timers.size,0);
 console.log('PASS: guest identity mode retained, fresh ROM bootstrap, policy denial not retried, ROM change cancels retry');
})().catch(e=>{console.error(e);process.exitCode=1});

