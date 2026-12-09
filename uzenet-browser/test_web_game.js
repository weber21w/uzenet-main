const assert=require('node:assert/strict');
const fs=require('fs'),http=require('http'),net=require('net'),path=require('path');
const {chromium}=require('playwright');
const symbols={};for(const line of fs.readFileSync('C:/uzebox-master/demos/SFA2/build/audio-fifo/SFA2-walk.sym','utf8').split('\n')){const v=line.trim().split(/\s+/);if(v.length>=3)symbols[v.at(-1)]=parseInt(v[0],16)&4095;}
const addr={menu:symbols.game_menu,hold:symbols.game_net_hold,select:symbols.game_title_choice,network:symbols.network,uart:symbols.un_uart+34,error:symbols.walk_error,slot:symbols.game_player};
(async()=>{
const root=path.resolve(__dirname,'../uzenet-site'),fixture=JSON.parse(fs.readFileSync(path.resolve(__dirname,'../build/browser-fixture.json')));
const server=http.createServer((req,res)=>{if(req.url==='/api/me'){let i=fixture.cookies.indexOf(req.headers.cookie);res.setHeader('Content-Type','application/json');res.end(JSON.stringify({csrf_token:fixture.tokens[i]}));return;}
let name=path.resolve(root,'.'+req.url.split('?')[0]);if(name===path.join(root,'try'))name+='/index.html';if(name.endsWith(path.sep))name+='index.html';if(!name.startsWith(root+path.sep)){res.writeHead(403).end();return;}fs.readFile(name,(e,b)=>{res.writeHead(e?404:200,{'Content-Type':({'.js':'text/javascript','.wasm':'application/wasm','.html':'text/html'})[path.extname(name)]||'application/octet-stream'});res.end(e?'Missing':b);});});
server.on('upgrade',(req,socket,head)=>{let upstream=net.connect(18841,'127.0.0.1',()=>{upstream.write(req.method+' '+req.url+' HTTP/1.1\r\n'+Object.entries(req.headers).map(([k,v])=>k+': '+v).join('\r\n')+'\r\n\r\n');if(head.length)upstream.write(head);socket.pipe(upstream).pipe(socket);});upstream.on('error',()=>socket.destroy());socket.on('error',()=>upstream.destroy());});
await new Promise(r=>server.listen(18840,r));const browser=await chromium.launch({channel:'msedge',headless:true,args:['--disable-background-timer-throttling','--disable-renderer-backgrounding','--mute-audio']});
let pages=[];try{for(let i=0;i<2;i++){const ctx=await browser.newContext({viewport:{width:1000,height:900}});await ctx.addCookies([{name:'uzenet_session',value:fixture.cookies[i].split('=')[1],url:'http://localhost:18840'}]);const p=await ctx.newPage();p.on('pageerror',console.error);await p.goto('http://localhost:18840/try/');await p.waitForFunction(()=>Module.ready);await p.evaluate(a=>window.testAddr=a,addr);await p.locator('#rom').setInputFiles('C:/uzebox-master/demos/SFA2/default/SFA2.uze');await p.waitForTimeout(12000);await p.locator('#audio').click();await p.locator('#online').click();await p.waitForTimeout(1500);console.log(i,await p.locator('#networkStatus').textContent());pages.push(p);}
for(const p of pages){await p.bringToFront();await p.locator('canvas').click({position:{x:300,y:220}});await p.keyboard.press('Enter',{delay:1000});}
await pages[0].waitForTimeout(5000);
const tap=async(p,key)=>{await p.bringToFront();await p.locator('canvas').focus();await p.keyboard.press(key,{delay:200});};
const title=p=>p.waitForFunction(()=>Module._web_read_sram(testAddr.menu)===2 && Module._web_read_sram(testAddr.network)===0 && Module._web_read_sram(testAddr.error)===0,null,{timeout:30000});
console.log('Checking unmatched cancellation and retry');
await tap(pages[0],'ArrowUp');await tap(pages[0],'Enter');
await pages[0].waitForFunction(()=>Module._web_read_sram(testAddr.network)===2 && Module.uzenetMetrics.sent>20);
await pages[0].waitForTimeout(1000);
assert.equal(await pages[0].evaluate(()=>Module._web_read_sram(testAddr.error)),1,'connecting status remains visible');
await pages[0].screenshot({path:path.resolve(__dirname,'../build/sfa2-connecting.png')});
await tap(pages[0],'Space');await title(pages[0]);
await pages[0].waitForFunction(()=>document.querySelector('#networkStatus').textContent.includes('game closed its network session'));
await pages[0].locator('#online').click();
await pages[0].waitForFunction(()=>document.querySelector('#networkStatus').textContent.startsWith('Connected as'));
console.log('PASS: Select cancels, restores title and releases the browser session');
for(const p of pages){if(await p.evaluate(()=>Module._web_read_sram(testAddr.select))!==2)await tap(p,'ArrowUp');await tap(p,'Enter');}
await pages[0].waitForTimeout(12000);
console.log('Waiting for character selection');for(const p of pages) await p.waitForFunction(()=>Module._web_read_sram(testAddr.menu)===1 && Module.uzenetMetrics.received>500,null,{timeout:120000});
for(let i=0;i<2;i++){console.log('selection',i,await pages[i].evaluate(()=>({menu:Module._web_read_sram(testAddr.menu),slot:Module._web_read_sram(testAddr.slot),metrics:Module.uzenetMetrics})));await pages[i].screenshot({path:path.resolve(__dirname,`../build/sfa2-selection-${i}.png`)});}
const ordered=await Promise.all(pages.map(async p=>({p,seat:await p.evaluate(()=>Module._web_read_sram(testAddr.network+3))})));
ordered.sort((a,b)=>a.seat-b.seat);
for(const {p} of ordered){await p.bringToFront();await p.locator('canvas').click({position:{x:300,y:220}});await p.keyboard.press('Enter',{delay:1000});await p.waitForTimeout(5000);console.log('selected',await p.evaluate(()=>({menu:Module._web_read_sram(testAddr.menu),slot:Module._web_read_sram(testAddr.slot),metrics:Module.uzenetMetrics})));}
console.log('Waiting for combat');for(const p of pages) await p.waitForFunction(()=>Module._web_read_sram(testAddr.menu)===0,null,{timeout:120000});
await pages[0].waitForTimeout(10000);
for(const p of pages){const result=await p.evaluate(()=>({menu:Module._web_read_sram(testAddr.menu),error:Module._web_read_sram(testAddr.network+2),received:Module.uzenetMetrics.received}));assert.equal(result.menu,0);assert.equal(result.error,0);assert.ok(result.received>5000);}
console.log('PASS: two AVR SFA2 browser instances matched, selected characters and ran combat without a game network error');
for(let i=0;i<2;i++){await pages[i].screenshot({path:path.resolve(__dirname,`../build/sfa2-browser-${i}.png`)});console.log(i,await pages[i].evaluate(()=>({metrics:Module.uzenetMetrics,frames:Module._main_web_frame_count(),uart:Module._web_uart_diagnostic(),menu:Module._web_read_sram(testAddr.menu),network:[testAddr.network,testAddr.network+1,testAddr.network+2,testAddr.uart].map(a=>Module._web_read_sram(a))})));}
console.log('Checking peer departure and offline connection error');
await pages[0].locator('#online').click();
await pages[1].waitForFunction(()=>Module._web_read_sram(testAddr.error)===1,null,{timeout:15000});
await pages[1].screenshot({path:path.resolve(__dirname,'../build/sfa2-peer-left.png')});
await title(pages[1]);
await tap(pages[1],'Enter');
await pages[1].waitForFunction(()=>Module._web_read_sram(testAddr.network)===6,null,{timeout:10000});
assert.equal(await pages[1].evaluate(()=>Module._web_read_sram(testAddr.error)),1);
await pages[1].screenshot({path:path.resolve(__dirname,'../build/sfa2-offline-error.png')});
await title(pages[1]);
console.log('PASS: peer departure and offline startup show an error and return to the title');
}finally{for(let i=0;i<pages.length;i++){console.log('final state',i,await pages[i].evaluate(()=>({menu:Module._web_read_sram(testAddr.menu),hold:Module._web_read_sram(testAddr.hold),select:Module._web_read_sram(testAddr.select),network:[testAddr.network,testAddr.network+1,testAddr.network+2,testAddr.uart].map(a=>Module._web_read_sram(a)),metrics:Module.uzenetMetrics})));await pages[i].screenshot({path:path.resolve(__dirname,`../build/sfa2-browser-${i}.png`)});}await browser.close();server.close();}
})().catch(e=>{console.error(e);process.exit(1)});

