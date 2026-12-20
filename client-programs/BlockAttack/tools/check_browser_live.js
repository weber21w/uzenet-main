/* Two temporary guests use a private diagnostic matchmaking ID. */
const fs=require('fs'),path=require('path'),assert=require('assert');
const {chromium}=require('playwright');
const root=path.resolve(__dirname,'..'),out=path.join(root,'default/browser-test');
fs.mkdirSync(out,{recursive:true});
const symbols={};
for(const line of fs.readFileSync(path.join(root,'default/BlockAttackNet.sym'),'utf8').split('\n')) {
 const v=line.trim().split(/\s+/);if(v.length===3)symbols[v[2]]=parseInt(v[0],16)&4095;
}
const layout=fs.readFileSync(path.join(root,'default/network-test/async-layout.bin'));
const fields=['phase','role','failed','captured','played','ticks','p2','x','y','garbage','done','game_over'];
const offsets=Object.fromEntries(fields.map((n,i)=>[n,layout.readUInt16LE(i*2)]));
const room=('B'+Date.now().toString(16).slice(-7)).toUpperCase();
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--disable-background-timer-throttling','--disable-renderer-backgrounding','--mute-audio']});
 const pages=[],samples=[];
 const snapshot=p=>p.evaluate(()=>{
  const {s,o}=window.diag,a=s.ba_netplay,n=s.net,u8=x=>Module._web_read_sram(x),u16=x=>u8(x)|(u8(x+1)<<8);
  return {time:performance.now(),video:Module._main_web_frame_count(),frontend:u8(s.ba_frontend_state),error:u8(s.ba_title_status),phase:u8(n+o.phase),failed:u8(a+o.failed),captured:u16(a+o.captured),sent:u16(a+o.captured+2),received:u16(a+o.captured+4),played:u16(a+o.played),uart:Array.from({length:4},(_,i)=>u8(n+i)),metrics:{...Module.uzenetMetrics},status:document.querySelector('#networkStatus').textContent};
 });
 const tap=async(p,key)=>{await p.locator('canvas').focus();await p.keyboard.press(key,{delay:180});};
 try {
  for(let i=0;i<2;i++) {
   const ctx=await browser.newContext({viewport:{width:1000,height:900}});
   await ctx.addInitScript(room=>{
    window.diagTraffic=[];
    function packet(direction,data){
     const b=data instanceof ArrayBuffer?new Uint8Array(data):ArrayBuffer.isView(data)?new Uint8Array(data.buffer,data.byteOffset,data.byteLength):null;
     if(!b||b[0]!==2||b.length<49)return;
     const p=b.subarray(1),u32=o=>(p[o]|p[o+1]<<8|p[o+2]<<16|p[o+3]<<24)>>>0;
     if(diagTraffic.length<20000)diagTraffic.push({at:performance.timeOrigin+performance.now(),direction,kind:p[4],peer:p[5],source:p[22],match:Array.from(p.slice(6,14),x=>x.toString(16).padStart(2,'0')).join(''),sequence:u32(14),id:u32(18),offset:p[26],count:p[27],lane:p[29]});
    }
    const NativeSocket=WebSocket;
    window.WebSocket=class extends NativeSocket {
     constructor(...args){super(...args);this.addEventListener('message',event=>packet('rx',event.data));}
    };
    const send=WebSocket.prototype.send;
    WebSocket.prototype.send=function(data){
     let b=data instanceof ArrayBuffer?new Uint8Array(data):ArrayBuffer.isView(data)?new Uint8Array(data.buffer,data.byteOffset,data.byteLength):null;
     if(b&&b.length===26&&b[0]===1&&b[1]===0x79){b=b.slice();for(let j=0;j<8;j++)b[j+3]=room.charCodeAt(j);data=b;}
     packet('tx',data);
     return send.call(this,data);
    };
   },room);
   const p=await ctx.newPage();pages.push(p);p.on('pageerror',e=>console.error(e.message));
   await p.goto('https://uzenet.us/try/');await p.waitForFunction(()=>window.Module&&Module.ready);
   await p.evaluate(diag=>window.diag=diag,{s:symbols,o:offsets});
   await p.locator('#rom').setInputFiles(path.join(root,'default/BlockAttackNet.uze'));
   await p.waitForTimeout(3000);await p.locator('#guest').click();
   await p.waitForFunction(()=>document.querySelector('#networkStatus').textContent.startsWith('Connected as'),null,{timeout:20000});
  }
  for(const p of pages){await tap(p,'ArrowDown');await tap(p,'Enter');}
  for(const p of pages)await p.waitForFunction(()=>Module._web_read_sram(diag.s.net+diag.o.phase)===5,null,{timeout:30000});
  for(let i=0;i<90;i++) {
   await pages[0].waitForTimeout(1000);
   const sample=await Promise.all(pages.map(snapshot));samples.push(sample);console.log(JSON.stringify(sample));
   if(sample.some(x=>x.error===3||x.failed||x.frontend!==1))break;
   if(i%5===0)for(const p of pages)await tap(p,i%10?'ArrowLeft':'ArrowRight');
  }
 } finally {
  const traffic=await Promise.all(pages.map(p=>p.evaluate(()=>diagTraffic)));
  fs.writeFileSync(path.join(out,'timing.json'),JSON.stringify({room,samples,traffic},null,2));
  for(let i=0;i<pages.length;i++){console.log('final',await snapshot(pages[i]));await pages[i].screenshot({path:path.join(out,`player-${i}.png`)});}
  await browser.close();
 }
})().catch(e=>{console.error(e);process.exitCode=1});
