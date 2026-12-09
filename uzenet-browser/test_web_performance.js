const fs=require('fs'),http=require('http'),net=require('net'),path=require('path');
const assert=require('node:assert/strict');
const {chromium}=require('playwright');
const symbols={};
for(const line of fs.readFileSync('C:/uzebox-master/demos/SFA2/build/audio-fifo/SFA2-walk.sym','utf8').split('\n')){
 const v=line.trim().split(/\s+/); if(v.length>=3)symbols[v.at(-1)]=parseInt(v[0],16)&4095;
}
const addr={menu:symbols.game_menu,select:symbols.game_title_choice,scene:symbols.walk_scene_tick,present:symbols.walk_presentations,network:symbols.network,prefight:symbols.game_prefight};
const root='C:/uzenet-master/uzenet-site',fixture=JSON.parse(fs.readFileSync('C:/uzenet-master/build/browser-fixture.json'));
let delay=Number(process.env.EXTRA_RTT_MS||20);
const results=[];
const sockets=new Set();
const server=http.createServer((req,res)=>{
 if(req.url==='/api/me'){const i=fixture.cookies.indexOf(req.headers.cookie);res.setHeader('Content-Type','application/json');res.end(JSON.stringify({csrf_token:fixture.tokens[i]}));return;}
 let name=path.resolve(root,'.'+req.url.split('?')[0]);if(name===path.join(root,'try'))name+='/index.html';if(name.endsWith(path.sep))name+='index.html';
 if(!name.startsWith(path.resolve(root)+path.sep)){res.writeHead(403).end();return;}
 fs.readFile(name,(e,b)=>{res.writeHead(e?404:200,{'Content-Type':({'.js':'text/javascript','.wasm':'application/wasm','.html':'text/html'})[path.extname(name)]||'application/octet-stream'});res.end(e?'Missing':b);});
});
server.on('upgrade',(req,socket,head)=>{
 socket.setNoDelay(true);
 sockets.add(socket);socket.on('close',()=>sockets.delete(socket));
 const upstream=net.connect(18841,'127.0.0.1',()=>{
  upstream.setNoDelay(true);
  upstream.write(req.method+' '+req.url+' HTTP/1.1\r\n'+Object.entries(req.headers).map(([k,v])=>k+': '+v).join('\r\n')+'\r\n\r\n');
  if(head.length)upstream.write(head);socket.pipe(upstream);
 });
 upstream.on('data',data=>setTimeout(()=>{if(!socket.destroyed)socket.write(data);},delay));
 upstream.on('error',()=>socket.destroy());socket.on('error',()=>upstream.destroy());socket.on('close',()=>upstream.destroy());
});
async function main(){
 await new Promise(r=>server.listen(18840,r));
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--disable-background-timer-throttling','--disable-renderer-backgrounding','--mute-audio']});
 const pages=[];
 const tap=async(p,key)=>{await p.bringToFront();await p.locator('canvas').focus();await p.keyboard.press(key,{delay:250});};
 const state=p=>p.evaluate(()=>{const u16=a=>Module._web_read_sram(a)|(Module._web_read_sram(a+1)<<8);return {time:performance.now(),video:Module._main_web_frame_count(),scene:u16(testAddr.scene),present:u16(testAddr.present),menu:Module._web_read_sram(testAddr.menu),prefight:u16(testAddr.prefight),network:[0,1,2].map(i=>Module._web_read_sram(testAddr.network+i)),requests:netPerf.requests,replies:netPerf.replies,repairs:netPerf.repairs,rtts:netPerf.rtts.splice(0)};});
 const measure=async(label,ms=10000)=>{
  const before=await Promise.all(pages.map(state));await pages[0].waitForTimeout(ms);const after=await Promise.all(pages.map(state));
  const result=after.map((a,i)=>{const b=before[i],s=(a.time-b.time)/1000,rt=a.rtts.sort((a,b)=>a-b);return {player:i,menu:a.menu,videoHz:+((a.video-b.video)/s).toFixed(1),gameUpdateHz:+(((a.scene-b.scene)&65535)/s).toFixed(1),presentationHz:+(((a.present-b.present)&65535)/s).toFixed(1),exchanges:a.replies-b.replies,repairs:a.repairs-b.repairs,rttMedianMs:Math.round(rt[Math.floor(rt.length/2)]||0),rtt95Ms:Math.round(rt[Math.floor(rt.length*.95)]||0),network:a.network};});
  const record={label,addedRttMs:delay,result};results.push(record);console.log(JSON.stringify(record));
  for(const item of result){assert.equal(item.network[2],0);assert.equal(item.repairs,0);assert.ok(item.gameUpdateHz>=55,'Gameplay must sustain at least 55 updates/sec');}
 };
 try{
  for(let i=0;i<2;i++){
   const ctx=await browser.newContext({viewport:{width:1000,height:900}});await ctx.addCookies([{name:'uzenet_session',value:fixture.cookies[i].split('=')[1],url:'http://localhost:18840'}]);
   const p=await ctx.newPage();p.on('pageerror',console.error);await p.goto('http://localhost:18840/try/');await p.waitForFunction(()=>Module.ready);
   await p.evaluate(a=>{
    window.testAddr=a;window.netPerf={requests:0,replies:0,repairs:0,rtts:[]};const pending=new Map();
    function observe(rx){let bytes=[],escape=false;return value=>{if(value===126){if(bytes.length>=4){const tag=bytes[1];if(!rx&&bytes[0]===0x30){pending.set(tag,{op:bytes[2],at:performance.now()});if(bytes[2]===3)netPerf.requests++;}else if(rx&&bytes[0]===0xb1){const request=pending.get(tag);if(bytes[2]&0x20)netPerf.repairs++;if(request&&request.op===3){netPerf.replies++;netPerf.rtts.push(performance.now()-request.at);}pending.delete(tag);}}bytes=[];escape=false;return;}if(escape){value^=32;escape=false;}else if(value===125){escape=true;return;}bytes.push(value);};}
    const tx=observe(false),rx=observe(true),send=Module.uzenetByte,reply=Module.uzenetReply;
    Module.uzenetByte=b=>{tx(b);return send(b);};Module.uzenetReply=b=>{rx(b);return reply(b);};
   },addr);
   await p.locator('#rom').setInputFiles('C:/uzebox-master/demos/SFA2/default/SFA2.uze');await p.waitForTimeout(12000);await p.locator('#audio').click();pages.push(p);
  }
  for(const p of pages){await p.locator('canvas').click({position:{x:300,y:220}});await p.keyboard.press('Enter',{delay:1000});}await pages[0].waitForTimeout(5000);
  await measure('offline title');
  for(const p of pages){await p.locator('#online').click();await p.waitForFunction(()=>document.querySelector('#networkStatus').textContent.startsWith('Connected as'));await tap(p,'ArrowUp');await tap(p,'Enter');}
  for(const p of pages)await p.waitForFunction(()=>Module._web_read_sram(testAddr.menu)===1&&Module.uzenetMetrics.received>500,null,{timeout:120000});
  await measure('online selection');
  const ordered=await Promise.all(pages.map(async p=>({p,seat:await p.evaluate(()=>Module._web_read_sram(testAddr.network+3))})));
  ordered.sort((a,b)=>a.seat-b.seat);
  for(const {p} of ordered){await tap(p,'Enter');await p.waitForTimeout(2000);console.log('selected',await state(p));}
  await pages[0].waitForFunction(()=>Module._web_read_sram(testAddr.menu)===3,null,{timeout:90000});
  const start=Date.now();
  for(let i=0;i<24;i++){if((await state(pages[0])).menu===0)break;await pages[0].waitForTimeout(5000);console.log('VS progress',await Promise.all(pages.map(state)));}
  for(const p of pages)assert.equal((await state(p)).menu,0,'Reached combat');
  console.log('Remaining VS time in local test (seconds):',(Date.now()-start)/1000);
  for(const p of pages)await p.waitForFunction(()=>!(Module._web_read_sram(testAddr.prefight)|Module._web_read_sram(testAddr.prefight+1)<<8),null,{timeout:30000});
  await measure('online combat');
  fs.writeFileSync('C:/uzenet-master/build/browser-local-performance-result.json',JSON.stringify(results,null,2));
 }finally{for(const p of pages)console.log('final',await state(p),await p.locator('#networkStatus').textContent());await browser.close();for(const socket of sockets)socket.destroy();server.close();}
}
main().catch(e=>{console.error(e);process.exitCode=1;});
