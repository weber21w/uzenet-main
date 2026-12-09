const assert=require('node:assert/strict'),fs=require('fs'),http=require('http'),net=require('net'),path=require('path');
const {chromium}=require('playwright');
const root=path.resolve(__dirname,'../uzenet-site'),out=path.resolve(__dirname,'../build/radio-browser-test');
const symbols={};for(const line of fs.readFileSync(path.resolve(__dirname,'../client-programs/UzenetRadio/build/browser.sym'),'utf8').split('\n')){
  const v=line.trim().split(/\s+/);if(v.length===3)symbols[v[2]]=parseInt(v[0],16)&4095;
}
(async()=>{
const server=http.createServer((req,res)=>{
  if(req.url==='/api/config'){res.setHeader('Content-Type','application/json');res.end('{"browser_guests":true}');return;}
  if(req.url==='/api/roms'){res.setHeader('Content-Type','application/json');res.end('{"roms":[]}');return;}
  let name=path.resolve(root,'.'+req.url.split('?')[0]);if(name===path.join(root,'try'))name=path.join(name,'index.html');
  if(!name.startsWith(root+path.sep)){res.writeHead(403).end();return;}
  fs.readFile(name,(e,b)=>{res.writeHead(e?404:200,{'Content-Type':({'.js':'text/javascript','.wasm':'application/wasm','.html':'text/html'})[path.extname(name)]||'application/octet-stream'});res.end(e?'Missing':b);});
});
server.on('upgrade',(req,socket,head)=>{const upstream=net.connect(18841,'127.0.0.1',()=>{
  upstream.write(req.method+' '+req.url+' HTTP/1.1\r\n'+Object.entries(req.headers).map(([k,v])=>k+': '+v).join('\r\n')+'\r\n\r\n');
  if(head.length)upstream.write(head);socket.pipe(upstream).pipe(socket);
});upstream.on('error',()=>socket.destroy());socket.on('error',()=>upstream.destroy());});
await new Promise(r=>server.listen(18840,r));
const browser=await chromium.launch({channel:'msedge',headless:true,args:['--disable-background-timer-throttling','--disable-renderer-backgrounding','--mute-audio']});
const page=await browser.newPage({viewport:{width:1000,height:900}});page.on('pageerror',console.error);
try{
  await page.goto('http://localhost:18840/try/');await page.waitForFunction(()=>Module.ready);
  await page.evaluate(s=>{window.sym=s;window.read=(name,n=1)=>{let v=0;for(let i=0;i<n;i++)v+=Module._web_read_sram((sym[name]+i)&4095)*2**(8*i);return v;};},symbols);
  await page.locator('#rom').setInputFiles(path.resolve(__dirname,'../client-programs/UzenetRadio/default/UN_RADIO.UZE'));
  if(await page.locator('#audio').textContent()==='Enable audio') await page.locator('#audio').click();await page.locator('#guest').click();
  await page.waitForFunction(()=>document.querySelector('#networkStatus').textContent.includes('Radio is online'),null,{timeout:30000});
  await page.waitForFunction(()=>read('capabilities_received')===1,null,{timeout:45000});
  await page.waitForFunction(()=>read('list_count')===1,null,{timeout:30000});
  await page.evaluate(()=>document.addEventListener('keydown',e=>{if(e.key==='Tab')e.preventDefault();},true));
  await page.locator('canvas').focus();await page.keyboard.press('Enter',{delay:200});
  await page.waitForFunction(()=>read('playback_started')===1,null,{timeout:45000});
  await page.waitForFunction(()=>{const pcm=Array.from({length:128},(_,i)=>Module._web_read_sram((sym.mix_buf+i)&4095));return Math.max(...pcm)>Math.min(...pcm);},null,{timeout:10000});
  const rows=[];
  for(let i=0;i<40;i++){
    rows.push(await page.evaluate(()=>{const pcm=Array.from({length:128},(_,i)=>Module._web_read_sram((sym.mix_buf+i)&4095));return {
      frames:Module._main_web_frame_count(),buffer:read('jitter_count',4),drops:read('packet_drops',2),underruns:read('underruns',2),bits:read('current_bits'),min:Math.min(...pcm),max:Math.max(...pcm),metrics:{...Module.uzenetMetrics}};}));
    await page.waitForTimeout(500);
  }
  fs.writeFileSync(path.join(out,'web-observations.json'),JSON.stringify(rows,null,2));
  assert(rows.every(r=>r.max>r.min));assert.equal(rows.at(-1).drops,0);assert.equal(rows.at(-1).underruns,0);
  await page.keyboard.press('a',{delay:150});
  await page.waitForFunction(()=>read('streaming_requested')===0);
  for(let i=0;i<5;i++){
    if(await page.evaluate(()=>read('list_mode')===4)) break;
    await page.keyboard.press('Tab',{delay:150});await page.waitForTimeout(1000);
    await page.locator('canvas').focus();
  }
  await page.waitForFunction(()=>read('list_mode')===4 && read('list_count')===1,null,{timeout:30000});
  await page.keyboard.press('Enter',{delay:150});
  await page.waitForFunction(()=>read('playback_started')===1,null,{timeout:45000});
  await page.waitForFunction(()=>{const pcm=Array.from({length:128},(_,i)=>Module._web_read_sram((sym.mix_buf+i)&4095));return Math.max(...pcm)>Math.min(...pcm);},null,{timeout:10000});
  console.log('PASS: controller station search and playback');
  console.log('PASS: guest browser Radio receives and decodes sustained audio',rows.at(-1));
}finally{
  console.log(await page.locator('#networkStatus').textContent());
  console.log(await page.evaluate(()=>({caps:read('capabilities_received'),list:read('list_count'),playing:read('playback_started'),metrics:Module.uzenetMetrics})));
  await page.screenshot({path:path.join(out,'web-radio.png')});await browser.close();server.close();
}
})().catch(e=>{console.error(e);process.exitCode=1;});

