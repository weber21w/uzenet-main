/* Run the actual pinned WASM and AVR cartridge with a fixture-only websocket.
 * Live TLS/Room authorization is exercised separately by the bridge suite. */
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const http = require('node:http');
const {execFileSync} = require('node:child_process');
const directory = __dirname;
const root = path.resolve(process.env.UZE_BROWSER_PROJECT || path.join(directory, '../..'));
const {chromium} = require(process.env.UZE_PLAYWRIGHT_MODULE || path.join(root, '../build/browser-test-deps/node_modules/playwright'));
const release = JSON.parse(fs.readFileSync(path.join(root,'official-rom.json'),'utf8'));
const rom = fs.readFileSync(path.join(root, 'default/UZEBROWS.uze'));
const crypto = require('node:crypto');
const digest = crypto.createHash('sha256').update(rom).digest('hex');
const symbols = {};
for (const row of execFileSync('avr-nm', ['-n', path.join(root,'default/UZEBROWS.elf')], {encoding:'utf8'}).trim().split('\n')) {
  const cells = row.trim().split(/\s+/);
  if (cells.length === 3 && parseInt(cells[0],16) >= 0x800000) symbols[cells[2]] = parseInt(cells[0],16)-0x800000;
}
const server = http.createServer((req,res) => {
  const pathname = new URL(req.url,'http://localhost').pathname;
  if (pathname === '/api/roms') {
    res.setHeader('Content-Type','application/json');
    res.end(JSON.stringify({roms:[{id:40,room_rom_id:'UZWEB001',file_name:'UZEBROWS.UZE',file_size:rom.length,sha256:digest,build:release.build,version:release.version}]}));
  } else if (pathname === '/api/roms/40/download') { res.end(rom); }
  else if (pathname === '/api/me') {
    res.setHeader('Content-Type','application/json');res.end(JSON.stringify({csrf_token:'fixture-only',permissions:['room.use','browser.use']}));
  } else {
    const relative = pathname === '/' ? 'index.html' : pathname.replace(/^\//,'');
    const target = path.resolve(directory,relative);
    if (!target.startsWith(directory+path.sep) || !fs.existsSync(target) || !fs.statSync(target).isFile()) {res.statusCode=404;res.end();return;}
    if (target.endsWith('.wasm')) res.setHeader('Content-Type','application/wasm');
    else if (target.endsWith('.js')) res.setHeader('Content-Type','text/javascript');
    else if (target.endsWith('.html')) res.setHeader('Content-Type','text/html');
    res.end(fs.readFileSync(target));
  }
});

(async()=>{
  await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
  const base='http://127.0.0.1:'+server.address().port;
  const browser=await chromium.launch({headless:true,args:['--mute-audio','--disable-background-timer-throttling','--disable-renderer-backgrounding']});
  const context=await browser.newContext({viewport:{width:1200,height:1100}});
  const page=await context.newPage();
  const errors=[];
  page.on('pageerror',error=>errors.push(error.message));
  try {
    await page.addInitScript(()=>{
      window.fixtureSockets=[];window.fixtureWire=[];
      window.WebSocket=class {
        constructor(url){this.url=url;this.bufferedAmount=0;this.pending=[];fixtureSockets.push(this);setTimeout(()=>this.onopen?.(),0);}
        send(data){
          if(typeof data==='string'){
            const hello=JSON.parse(data);fixtureWire.push({handshake:hello});
            setTimeout(()=>this.onmessage?.({data:JSON.stringify({status:'connected',protocol:hello.protocol,player:'Fixture user'})}),0);return;
          }
          this.pending.push(...data);
          while(this.pending.length){
            const tag=this.pending[0];let n;
            if(tag===0x37){this.pending.shift();this.reply([0x38]);continue;}
            if(tag===0x20){n=14;if(this.pending.length<n)break;const identity=this.pending.splice(0,n);fixtureWire.push({identity});this.reply([0x36,0,0,0,0,0,0,0,0,0]);continue;}
            if(tag===0xfb){if(this.pending.length<2)break;n=this.pending[1]+2;if(this.pending.length<n)break;const p=this.pending.splice(0,n);fixtureWire.push({packet:p});
              if(p[3]===0x20)this.reply([0xfb,14,2,0xa0,p[4],p[5],0x78,0x56,0x34,0x12,...p.slice(10)]);
              else this.reply([0xfb,8,2,0xa2,p[4],p[5],0x78,0x56,0x34,0x12]);
              continue;
            }
            throw new Error('Unexpected fixture UART command '+tag.toString(16));
          }
        }
        reply(bytes){setTimeout(()=>this.onmessage?.({data:new Uint8Array(bytes).buffer}),0);}
        close(){setTimeout(()=>this.onclose?.({code:1000,reason:'Fixture closed'}),0);}
      };
    });
    await page.goto(base);
    await page.waitForFunction(()=>Module.ready && Module.browserLoaded,null,{timeout:90000});
    const loaded=await page.evaluate(async()=>{
      const data=Module.FS.readFile('/user/roms/UZEBROWS.UZE');
      return {size:data.length,sha:Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',data)),v=>v.toString(16).padStart(2,'0')).join(''),isolated:Module.browserStorageIsolated,databases:(await indexedDB.databases()).map(db=>db.name),config:Module.FS.readFile('/user/config.cfg',{encoding:'utf8'}),source:document.getElementById('browserSource').getAttribute('href')};
    });
    assert.equal(loaded.size,rom.length);assert.equal(loaded.sha,digest);assert.equal(loaded.isolated,true);assert.match(loaded.config,/SpiRamPagesMode=3/);
    assert.ok(loaded.databases.includes('/uzenet-browser/user'));assert.ok(!loaded.databases.includes('/user'));
    assert.equal(loaded.source,'/downloads/uzenet-browser-build'+release.build+'/source.tar.gz');
    await page.waitForFunction(s=>Module._web_read_sram(s.browser_boot_ready)===1,symbols,{timeout:90000});
    const boot=await page.evaluate(s=>({asset:Module._web_read_sram(s.browser_asset_loaded),rows:Array.from({length:28},(_,i)=>Module._web_read_sram(s.browser_rows+i*5)),firstPixel:Module._web_read_spiram(0x4000),baud:Module._web_uart_baud()}),symbols);
    assert.equal(boot.asset,1,'Appended UZE SD payload did not load');assert.deepEqual(boot.rows.slice(0,8),Array(8).fill(5));assert.equal(boot.rows[9],7);
    await page.locator('#online').click();
    await page.waitForFunction(s=>Module._web_read_sram(s.browser_link_state)===10,symbols,{timeout:90000});
    const online=await page.evaluate(s=>({state:Module._web_read_sram(s.browser_link_state),baud:Module._web_uart_baud(),metrics:Module.uzenetMetrics,wire:fixtureWire}),symbols);
    assert.equal(online.baud,9596);
    assert.equal(online.wire[0].handshake.protocol,'uzeweb-v1');
    assert.equal(online.wire[0].handshake.guest,undefined);
    assert.deepEqual(online.wire.find(x=>x.identity).identity,[0x20,...Array.from(new TextEncoder().encode('UZWEB001')),0x26,0,0,0x35,0]);
    assert.ok(online.wire.some(x=>x.packet?.[3]===0x20));
    assert.ok(online.metrics.received>0);
    await page.locator('#canvas').focus();
    await page.keyboard.press('Escape',{delay:150});
    await page.waitForFunction(()=>fixtureWire.some(x=>x.packet?.[3]===0x21 && x.packet[10]===16 && x.packet[11]===27));
    const box=await page.locator('#canvas').boundingBox();
    await page.mouse.move(box.x+box.width/2,box.y+box.height/2);
    await page.waitForTimeout(100);
    const pointerBefore=await page.evaluate(s=>[Module._web_read_sram(s.pointer_x)|(Module._web_read_sram(s.pointer_x+1)<<8),Module._web_read_sram(s.pointer_y)],symbols);
    await page.evaluate(()=>Module._web_browser_pad(128));
    await page.keyboard.press('a',{delay:100});
    await page.mouse.move(box.x+box.width/2+16,box.y+box.height/2+12);
    await page.mouse.down();await page.waitForTimeout(150);await page.mouse.up();
    await page.evaluate(()=>Module._web_browser_pad(0));
    await page.waitForFunction(()=>[5,18].every(kind=>fixtureWire.some(x=>x.packet?.[3]===0x21&&x.packet[10]===kind))&&fixtureWire.some(x=>x.packet?.[10]===16&&x.packet[11]===97));
    const pointerAfter=await page.evaluate(s=>[Module._web_read_sram(s.pointer_x)|(Module._web_read_sram(s.pointer_x+1)<<8),Module._web_read_sram(s.pointer_y)],symbols);
    assert.notDeepEqual(pointerAfter,pointerBefore,'Actual host mouse movement must reach the GPIO packet');
    await page.screenshot({path:path.join(directory,'wasm-browser-proof.png')});
    assert.deepEqual(errors,[]);
    await page.locator('#online').click();
    await page.route('**/api/me',route=>route.fulfill({status:200,contentType:'application/json',body:JSON.stringify({permissions:['room.use'],csrf_token:'fixture-only'})}));
    await page.locator('#online').click();
    await page.waitForFunction(()=>document.getElementById('networkStatus').textContent.includes('Web browser permission'));
    assert.equal(await page.evaluate(()=>fixtureSockets.length),1,'Missing permission must not open a websocket');
    await page.unroute('**/api/me');
    await page.route('**/api/me',route=>route.fulfill({status:401,body:'{}'}));
    await page.locator('#online').click();
    await page.waitForFunction(()=>document.getElementById('networkStatus').textContent.startsWith('Sign in'));
    assert.equal(await page.evaluate(()=>fixtureSockets.length),1,'Anonymous preview must not open a websocket');
    await page.locator('#guestOnline').click();
    await page.waitForFunction(()=>fixtureWire.some(x=>x.handshake?.guest===true));
    const guestHandshake=await page.evaluate(()=>fixtureWire.find(x=>x.handshake?.guest===true).handshake);
    assert.deepEqual(guestHandshake,{protocol:'uzeweb-v1',guest:true});
    assert.equal(await page.locator('#guestOnline').isDisabled(),true);
    await page.locator('#online').click();
    fs.writeFileSync(path.join(directory,'wasm-browser-proof.json'),JSON.stringify({romBytes:rom.length,romSha256:digest,boot,simultaneousInputs:true,emulatorSha256:Object.fromEntries(['cuzebox.js','cuzebox.wasm'].map(name=>[name,crypto.createHash('sha256').update(fs.readFileSync(path.join(directory,name))).digest('hex')])),online:{state:online.state,baud:online.baud,metrics:online.metrics},errors,checks:['pinned actual WASM','private browser storage','full UZE checksum','bundled SD asset','mixed mode rows','actual AVR AT bootstrap','uzeweb-v1 handshake','authenticated permission precheck','overlapping real GPIO pad + host mouse + UzeBus typing']},null,2)+'\n');
    console.log('PASS: actual WASM/AVR Mode748 boot, full UZE assets, transparent UART bootstrap, browser session, sign-in/permission checks');
  } catch(error) {
    console.error('Page diagnostics',await page.evaluate(s=>({status:document.getElementById('status')?.textContent,network:document.getElementById('networkStatus')?.textContent,state:Module._web_read_sram?.(s.browser_link_state),ready:Module._web_read_sram?.(s.browser_boot_ready),asset:Module._web_read_sram?.(s.browser_asset_loaded),wire:window.fixtureWire,metrics:Module.uzenetMetrics}),symbols).catch(()=>({})),errors);
    await page.screenshot({path:path.join(directory,'wasm-browser-failure.png')}).catch(()=>{});
    throw error;
  } finally {await browser.close();await new Promise(resolve=>server.close(resolve));}
})().catch(error=>{console.error(error);process.exitCode=1;server.close();});
