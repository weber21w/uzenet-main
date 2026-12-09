/* Exercise the page's actual connection callbacks without a live account. */
const assert=require('assert'),fs=require('fs'),vm=require('vm'),path=require('path');
let now=1000,id=0;const timers=new Map(),intervals=[],sockets=[],uart=[],mode=[],ticks=[];
const elements=Object.fromEntries(['online','guest','networkStatus','rom'].map(n=>[n,{addEventListener(name,fn){this[name]=fn;},textContent:'',disabled:false}]));
class Socket{
 constructor(){this.sent=[];this.bufferedAmount=0;sockets.push(this);}
 send(data){this.sent.push(data);}
 close(){this.onclose?.({code:1000,reason:''});}
 info(info){this.onmessage({data:JSON.stringify(info)});}
}
const Module={_web_uart_connect:v=>uart.push(v),_web_uart_radio:v=>mode.push(v),
 _web_net_receive:()=>1,_web_net_tick:()=>ticks.push(now),_web_net_recoverable:()=>1,
 _web_net_state:()=>4,canvas:{focus(){}},browserChat:{connect(){},disconnect(){},reset(){}}};
const sandbox={Module,console,WebSocket:Socket,Uint8Array,TextDecoder,JSON,window:{addEventListener(){}},
 document:{getElementById:n=>elements[n],addEventListener(){}},location:{protocol:'https:',hostname:'localhost',host:'localhost'},
 fetch:async url=>({ok:true,json:async()=>url==='/api/config'?{browser_guests:true}:{csrf_token:'fake'}}),
 Date:{now:()=>now},setTimeout:(fn,delay)=>{timers.set(++id,{fn,at:now+delay});return id;},clearTimeout:n=>timers.delete(n),
 setInterval:fn=>intervals.push(fn)};
vm.runInNewContext(fs.readFileSync(path.join(__dirname,'../uzenet-site/try/uzenet.js'),'utf8'),sandbox);
async function settle(){for(let i=0;i<6;i++)await Promise.resolve();}
async function advance(ms){now+=ms;for(const [key,t] of [...timers])if(t.at<=now){timers.delete(key);t.fn();}await settle();}
(async()=>{
 await settle();await elements.guest.click();let ws=sockets.at(-1);ws.onopen();
 ws.info({status:'connected',protocol:'packets-v1',reset:true,player:'TEST'});
 ws.info({status:'recovery_ready',resume:'a'.repeat(32)});
 const initialUart=uart.slice(),initialMode=mode.slice();
 ws.onclose({code:1006,reason:''});
 for(const fn of intervals)fn();assert(ticks.length,'module must keep ticking during recovery');
 await advance(250);const resumed=sockets.at(-1);resumed.onopen();
 assert.deepEqual(JSON.parse(resumed.sent[0]),{resume:'a'.repeat(32)});
 resumed.info({status:'resumed'});
 assert.deepEqual(uart,initialUart,'recovering reset the cartridge UART');
 assert.deepEqual(mode,initialMode,'recovering reset the embedded module');
 await elements.online.click();assert.equal(uart.at(-1),0);
 const count=sockets.length;await advance(20000);assert.equal(sockets.length,count,'explicit leave retried');
 // Without RC opt-in, legacy games retain the existing close/reset behavior.
 await elements.guest.click();ws=sockets.at(-1);ws.onopen();
 ws.info({status:'connected',protocol:'packets-v1',reset:true,player:'TEST'});
 ws.onclose({code:1006,reason:''});assert.equal(uart.at(-1),0);
 assert(!elements.networkStatus.textContent.includes('CPU'));
 console.log('PASS page recovery: UART/module preserved, bearer reattach, ticks continue, explicit leave and legacy close');
})().catch(e=>{console.error(e);process.exitCode=1;});
