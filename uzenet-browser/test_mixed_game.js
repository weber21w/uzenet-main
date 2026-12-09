const assert=require('node:assert/strict');
const fs=require('fs'),http=require('http'),net=require('net'),path=require('path');
const {chromium}=require('playwright');
const symbols={};for(const line of fs.readFileSync('C:/uzebox-master/demos/SFA2/build/audio-fifo/SFA2-walk.sym','utf8').split('\n')){const v=line.trim().split(/\s+/);if(v.length>=3)symbols[v.at(-1)]=parseInt(v[0],16)&4095;}
const addr={menu:symbols.game_menu,slot:symbols.game_player,error:symbols.network+2,seconds:symbols.game_seconds,phase:symbols.network,scene:symbols.walk_scene_tick,prefight:symbols.game_prefight,loadError:symbols.walk_error,ready:symbols.walk_ready};
(async()=>{
const root=path.resolve(__dirname,'../uzenet-site'),fixture=JSON.parse(fs.readFileSync(path.resolve(__dirname,'../build/browser-fixture.json')));
const server=http.createServer((req,res)=>{if(req.url==='/api/me'){let i=fixture.cookies.indexOf(req.headers.cookie);res.setHeader('Content-Type','application/json');res.end(JSON.stringify({csrf_token:fixture.tokens[i]}));return;}
let name=path.resolve(root,'.'+req.url.split('?')[0]);if(name===path.join(root,'try'))name+='/index.html';if(name.endsWith(path.sep))name+='index.html';if(!name.startsWith(root+path.sep)){res.writeHead(403).end();return;}fs.readFile(name,(e,b)=>{res.writeHead(e?404:200,{'Content-Type':({'.js':'text/javascript','.wasm':'application/wasm','.html':'text/html'})[path.extname(name)]||'application/octet-stream'});res.end(e?'Missing':b);});});
server.on('upgrade',(req,socket,head)=>{let upstream=net.connect(18841,'127.0.0.1',()=>{upstream.write(req.method+' '+req.url+' HTTP/1.1\r\n'+Object.entries(req.headers).map(([k,v])=>k+': '+v).join('\r\n')+'\r\n\r\n');if(head.length)upstream.write(head);socket.pipe(upstream).pipe(socket);});upstream.on('error',()=>socket.destroy());socket.on('error',()=>upstream.destroy());});
await new Promise(r=>server.listen(18840,r));const browser=await chromium.launch({channel:'msedge',headless:true,args:['--disable-background-timer-throttling','--disable-renderer-backgrounding','--mute-audio']});

let page,api;
async function connectApi(){
  const socket=net.connect(18842,'127.0.0.1');let buf='',pending=[],hello;
  const greeting=new Promise(r=>hello=r);
  socket.on('data',chunk=>{buf+=chunk;let i;while((i=buf.indexOf('\n'))>=0){const line=JSON.parse(buf.slice(0,i));buf=buf.slice(i+1);if(hello){hello(line);hello=null;}else {const done=pending.shift();if(done)done(line);}}});
  await greeting;
  return {socket,command:cmd=>new Promise((resolve,reject)=>{pending.push(v=>v.ok?resolve(v):reject(Error(JSON.stringify(v))));socket.write(cmd+'\n');})};
}
async function nativeState(){const out={};for(const [name,address] of Object.entries(addr)){const v=(await api.command('READ_MEM SRAM '+address+' '+(['scene','prefight'].includes(name)?2:1))).values;out[name]=v[0]+(v.length===2?v[1]*256:0);}return out;}
async function browserState(){return page.evaluate(a=>{const out={metrics:Module.uzenetMetrics};for(const [name,address] of Object.entries(a))out[name]=Module._web_read_sram(address)+(['scene','prefight'].includes(name)?Module._web_read_sram(address+1)*256:0);return out;},addr);}
async function key(k){await page.locator('canvas').click({position:{x:300,y:220}});await page.keyboard.press(k,{delay:1000});}
async function pad(mask){await api.command('SET_INPUT 0 '+mask+' 60');await page.waitForTimeout(1100);}
try{
 api=await connectApi();await api.command("RESET");
 const ctx=await browser.newContext({viewport:{width:1000,height:1000}});
 await ctx.addCookies([{name:'uzenet_session',value:fixture.cookies[0].split('=')[1],url:'http://localhost:18840'}]);
 page=await ctx.newPage();page.on('pageerror',e=>console.log('page error',String(e)));page.on('console',m=>{if(m.type()==='error')console.log('browser error',m.text());});await page.goto('http://localhost:18840/try/');await page.waitForFunction(()=>Module.ready);
 await page.locator('#rom').setInputFiles('C:/uzebox-master/demos/SFA2/default/SFA2.uze');await page.waitForTimeout(12000);
 await page.locator('#audio').click();await page.locator('#online').click();await page.waitForTimeout(2000);console.log('connection',await page.locator('#networkStatus').textContent());await page.waitForFunction(()=>document.getElementById('online').textContent==='Disconnect',null,{timeout:15000});
 if((await browserState()).menu!==2)await key('Enter');if((await nativeState()).menu!==2)await pad(8);
 for(let i=0;i<60;i++){if((await browserState()).menu===2&&(await nativeState()).menu===2)break;await page.waitForTimeout(1000);}
 await page.waitForTimeout(2000);
 await key('ArrowUp');await pad(16);await page.waitForTimeout(500);await key('Enter');await pad(8);
 console.log('Joining',await browserState(),await nativeState());
 let selected=false;
 for(let i=0;i<90;i++){
   await page.waitForTimeout(1000);let b=await browserState(),n=await nativeState();
   if(i%10===0)console.log('progress',b,n);
   assert.equal(b.error,0,'Browser network error');assert.equal(n.error,0,'Native network error');
   if(b.menu===1&&n.menu===1&&b.metrics.received>500){selected=true;break;}
 }
 assert.ok(selected,'Both players reached character selection');
 for(let i=0;i<8;i++){await key('Enter');await pad(8);await page.waitForTimeout(1500);if((await browserState()).menu!==1)break;}
 let combat=false;
 for(let i=0;i<120;i++){await page.waitForTimeout(1000);let b=await browserState(),n=await nativeState();if(i%10===0)console.log('loading',b,n);assert.equal(b.error,0);assert.equal(n.error,0);if(b.menu===0&&n.menu===0){combat=true;break;}}
 assert.ok(combat,'Both players reached combat');
 for(let i=0;i<30&&((await browserState()).prefight||(await nativeState()).prefight);i++)await page.waitForTimeout(1000);
 const before={browser:await browserState(),native:await nativeState(),time:Date.now()};
 await page.waitForTimeout(10000);
 const elapsed=(Date.now()-before.time)/1000;
 const rates={browser:(((await browserState()).scene-before.browser.scene)&65535)/elapsed,native:(((await nativeState()).scene-before.native.scene)&65535)/elapsed};
 console.log('Gameplay updates per second',rates);
 assert.ok(rates.browser>=50&&rates.native>=50,'Mixed gameplay must sustain at least 50 updates/sec');
 for(let i=0;i<8;i++){await key(i%2?'a':'ArrowRight');await pad(i%2?1:64);await page.waitForTimeout(1100);}
 const result={browser:await browserState(),native:await nativeState(),rates,nativeExecutable:'_obj_/speed-hint/cuzebox',identity:'real local service',transport:'browser WebSocket relay vs native ESP TLS/UDP'};
 assert.equal(result.browser.error,0);assert.equal(result.native.error,0);assert.equal(result.browser.menu,0);assert.equal(result.native.menu,0);
 fs.writeFileSync(path.resolve(__dirname,'../build/mixed-browser-native-result.json'),JSON.stringify(result,null,2));
 console.log('PASS: browser/native SFA2 matchmaking, character selection and combat inputs',result);
}finally{
 if(page){console.log('final browser',await browserState());await page.screenshot({path:path.resolve(__dirname,'../build/mixed-browser-native.png')});}
 if(api){console.log('final native',await nativeState());api.socket.destroy();}
 await browser.close();server.close();
}
})().catch(e=>{console.error(e);process.exit(1)});
