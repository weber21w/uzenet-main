/* GPL-3.0-or-later. Actual WASM/AVR -> signed-in bridge -> Identity/TLS Room
 * -> browser service. Uses only disposable local fixture accounts and keys. */
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const os = require('node:os');
const crypto = require('node:crypto');
const {spawn,execFileSync} = require('node:child_process');

const preview = __dirname;
const root = path.resolve(preview,'..');
const output = path.resolve(process.env.UZE_WEB_PROOF || path.join(preview,'proof'));
const python = process.env.UZE_WEB_FIXTURE_PYTHON || path.join(preview,'.venv/bin/python');
const backend = process.env.UZE_WEB_TEST_BACKEND || 'static';
const backendLabel = backend === 'chromium' ? 'Chromium' : 'Static HTML';
const guestMode = process.env.UZE_WEB_TEST_GUEST === '1';
const {chromium} = require(process.env.UZE_PLAYWRIGHT_MODULE || path.join(root,'../build/browser-test-deps/node_modules/playwright'));
const rom = fs.readFileSync(path.join(root,'default/UZEBROWS.uze'));
const release = JSON.parse(fs.readFileSync(path.join(root,'official-rom.json'),'utf8'));
const romSha256 = crypto.createHash('sha256').update(rom).digest('hex');
const names = {};
for (const line of execFileSync('avr-nm',['-n',path.join(root,'default/UZEBROWS.elf')],{encoding:'utf8'}).split('\n')) {
  const parts=line.trim().split(/\s+/);
  if(parts.length===3) {
    const address=parseInt(parts[0],16);
    if(address>=0x800000 && address<0x810000) names[parts[2]]=address-0x800000;
  }
}
for (const name of ['browser_boot_ready','browser_asset_loaded','browser_rows','browser_link_state']) assert.ok(Number.isSafeInteger(names[name]),'Missing ELF symbol '+name);
const font = Array.from(fs.readFileSync(path.join(root,'firmware/font6x8.inc'),'utf8').matchAll(/\{((?:0x[0-9a-f]+,?\s*){8})\}/gi), match => match[1].match(/0x[0-9a-f]+/gi).map(Number));
assert.equal(font.length,95,'Expected the actual 95 printable font glyphs');
const expectedImage = JSON.parse(execFileSync(python,['-c',[
  'import json,sys',
  'sys.path.insert(0,sys.argv[1])',
  'from server import encode_image',
  'from backends import demo_image',
  'image=encode_image(demo_image())',
  'assert sorted(image)==list(range(8,200))',
  'print(json.dumps([b for y in range(8,200) for b in image[y]]))'
].join(';'),path.join(root,'server')],{encoding:'utf8'}));
assert.equal(expectedImage.length,13824);
const expectedInline=JSON.parse(execFileSync(python,['-c',
  "import sys,json;sys.path.insert(0,sys.argv[1]);from server import encode_image;from backends import demo_image;d=encode_image(demo_image(),64,0);print(json.dumps([b for y in range(64) for b in d[y]]))",
  path.join(root,'server')],{encoding:'utf8'}));
const expectedSvg=JSON.parse(execFileSync(python,['-c',
 "import sys,json,io;sys.path.insert(0,sys.argv[1]);from PIL import Image;from server import encode_image;i=Image.new('RGB',(240,80),'red');i.paste((0,0,255),(120,0,240,80));b=io.BytesIO();i.save(b,format='PNG');d=encode_image(b.getvalue(),64,0);print(json.dumps([v for y in range(64) for v in d[y]]))",
 path.join(root,'server')],{encoding:'utf8'}));


const delay = ms => new Promise(resolve=>setTimeout(resolve,ms));
async function waitUntil(check,description,timeout=20000) {
  const deadline=Date.now()+timeout;
  while(Date.now()<deadline) {
    if(await check()) return;
    await delay(100);
  }
  throw new Error('Timed out: '+description);
}
async function stop(child) {
  if(!child || child.exitCode!==null || child.signalCode!==null) return;
  child.kill('SIGTERM');
  const deadline=Date.now()+15000;
  while(child.exitCode===null && child.signalCode===null && Date.now()<deadline) await delay(100);
  if(child.exitCode===null && child.signalCode===null) {
    child.kill('SIGKILL');
    await new Promise(resolve=>child.once('exit',resolve));
    throw new Error('Fixture did not clean up after SIGTERM');
  }
  if(child.exitCode!==0) throw new Error('Fixture exited with status '+child.exitCode+' signal '+child.signalCode);
}

(async()=>{
  fs.mkdirSync(output,{recursive:true});
  const temporary=fs.mkdtempSync(path.join(os.tmpdir(),'uzeweb-wasm-e2e-'));
  const readyPath=path.join(temporary,'ready.json');
  let child,browser,page;
  const errors=[];
  const started=Date.now();
  try {
    // Discard fixture output rather than collecting account/session material.
    // Only its non-secret ready URL/PID and status counts cross this boundary.
    child=spawn(python,[path.join(preview,'test_bridge_e2e.py'),'--serve-frontend','--ready',readyPath,'--backend',backend],{cwd:root,stdio:'ignore'});
    let spawnError;
    child.once('error',error=>{spawnError=error;});
    await waitUntil(()=>{
      if(spawnError) throw spawnError;
      if(child.exitCode!==null || child.signalCode!==null) throw new Error('Disposable bridge fixture exited before ready (status '+child.exitCode+')');
      return fs.existsSync(readyPath);
    },'real Identity/Room/bridge fixture ready',90000);
    const ready=JSON.parse(fs.readFileSync(readyPath,'utf8'));
    const origin=new URL(ready.url).origin;
    browser=await chromium.launch({headless:true,args:['--mute-audio','--disable-background-timer-throttling','--disable-renderer-backgrounding']});
    const context=await browser.newContext({viewport:{width:1200,height:1100}});
    page=await context.newPage();
    page.on('pageerror',error=>errors.push(error.message));
    // Starting at / obtains only the disposable fixture's ordinary HTTP cookie;
    // production cookies, credentials, account databases and service files are
    // neither consulted nor copied into this local test.
    await page.goto(origin+'/');
    await page.waitForFunction(()=>Module.ready && Module.browserLoaded,null,{timeout:90000});
    await page.waitForFunction(s=>Module._web_read_sram(s.browser_boot_ready)===1,names,{timeout:90000});
    const loaded=await page.evaluate(async()=>{
      const bytes=Module.FS.readFile('/user/roms/UZEBROWS.UZE');
      return {size:bytes.length,sha256:Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',bytes)),b=>b.toString(16).padStart(2,'0')).join('')};
    });
    assert.equal(loaded.size,rom.length);assert.equal(loaded.sha256,romSha256);
    assert.equal(await page.evaluate(s=>Module._web_read_sram(s.browser_asset_loaded),names),1);
    await page.evaluate(({font,names,expectedImage,expectedInline,expectedSvg})=>{
      const glyphs=new Map();
      font.forEach((bytes,index)=>glyphs.set(bytes.join(','),String.fromCharCode(index+32)));
      window.uzewebProofNames=names;
      window.uzewebExpectedImage=expectedImage;
      window.uzewebExpectedSvg=expectedSvg;
      window.uzewebTextRows=()=>{
        const bytes=Uint8Array.from({length:48*224},(_,i)=>Module._web_read_spiram(i));
        const rows=[];
        for(let row=0;row<28;row++) {
          if((Module._web_read_sram(names.browser_rows+row*5)&7)!==7) {rows.push('');continue;}
          let text='';
          for(let col=0;col<64;col++) {
            const glyph=[];
            for(let y=0;y<8;y++) {
              let value=0;
              for(let x=0;x<6;x++) {
                const pixel=col*6+x;
                value=(value<<1)|((bytes[(row*8+y)*48+(pixel>>3)]>>(7-(pixel&7)))&1);
              }
              glyph.push(value);
            }
            text+=glyphs.get(glyph.join(',')) || glyphs.get(glyph.map(value=>value^63).join(',')) || '?';
          }
          rows.push(text.trimEnd());
        }
        return rows;
      };
      window.uzewebInlineMatches=(expected=expectedInline)=>{
        const rows=Array.from({length:24},(_,i)=>Module._web_read_sram(names.browser_rows+(i+1)*5)&7);
        const first=rows.indexOf(5)+1;
        if(!first||rows.filter(mode=>mode===5).length!==8)return false;
        const base=0x4000+first*8*72;
        const bytes=Array.from({length:expected.length},(_,i)=>Module._web_read_spiram(base+i));
        for(let i=Module._web_read_sram(names.cursor_count)-1;i>=0;i--){
          const at=names.cursor_saved+i*6;
          const address=Module._web_read_sram(at)|(Module._web_read_sram(at+1)<<8);
          for(let j=0;j<Module._web_read_sram(at+2);j++){
            const offset=address+j-base;
            if(offset>=0&&offset<bytes.length)bytes[offset]=Module._web_read_sram(at+3+j);
          }
        }
        return bytes.every((value,i)=>value===expected[i]);
      };
      window.uzewebPictureMatches=()=>{
        for(let row=1;row<=24;row++) if((Module._web_read_sram(names.browser_rows+row*5)&7)!==5) return false;
        const bytes=Array.from({length:expectedImage.length},(_,i)=>Module._web_read_spiram(0x4000+8*72+i));
        // Remove only the reversible cursor from this copy, preserving the
        // actual emulated RAM and matching every server picture byte.
        const count=Module._web_read_sram(names.cursor_count);
        for(let i=count-1;i>=0;i--){
          const at=names.cursor_saved+i*6;
          const address=Module._web_read_sram(at)|(Module._web_read_sram(at+1)<<8);
          const length=Module._web_read_sram(at+2);
          for(let j=0;j<length;j++){
            const offset=address+j-(0x4000+8*72);
            if(offset>=0&&offset<bytes.length)bytes[offset]=Module._web_read_sram(at+3+j);
          }
        }
        if(bytes.some((value,i)=>value!==expectedImage[i]))return false;
        return true;
      };
    },{font,names,expectedImage,expectedInline,expectedSvg});
    if(guestMode)await context.clearCookies();
    await page.locator(guestMode?'#guestOnline':'#online').click();
    await page.waitForFunction(s=>Module._web_read_sram(s.browser_link_state)===10,names,{timeout:90000});
    await page.waitForFunction(label=>{
      const rows=uzewebTextRows();
      return rows[0]==='Uzenet Browser' && rows.some(text=>text.includes('built-in color picture')) &&
        rows.some(text=>text.includes('Visit example.com')) && rows[27].includes(label);
    },backendLabel,{timeout:90000});
    await page.waitForFunction(()=>uzewebInlineMatches(),null,{timeout:90000});
    const homeRows=await page.evaluate(()=>uzewebTextRows());
    await page.screenshot({path:path.join(output,'browser-home.png')});
    console.log('PASS: real AVR browser home through signed-in bridge, Identity and TLS Room');

    await page.locator('#canvas').focus();
    await page.evaluate(()=>Module._web_browser_pad(256));await delay(150);await page.evaluate(()=>Module._web_browser_pad(0));
    await page.waitForFunction(()=>uzewebPictureMatches(),null,{timeout:180000});
    await page.waitForFunction(label=>{
      const rows=uzewebTextRows();
      return rows[25].includes('built-in color picture') && rows[26].includes('B: return to page') && rows[27].includes(label);
    },backendLabel,{timeout:30000});
    const pictureRows=await page.evaluate(()=>uzewebTextRows());
    const modes=await page.evaluate(s=>Array.from({length:28},(_,i)=>Module._web_read_sram(s.browser_rows+i*5)&7),names);
    assert.deepEqual(modes.slice(1,25),Array(24).fill(5));
    await page.screenshot({path:path.join(output,'browser-picture.png')});
    console.log('PASS: actual gamepad A, mixed display, all 13824 picture bytes match server encoding');

    await page.keyboard.press('Escape',{delay:150});
    await page.waitForFunction(()=>{
      const rows=uzewebTextRows();return rows[0]==='Uzenet Browser' && rows.some(text=>text.includes('Visit example.com'));
    },null,{timeout:60000});
    await page.keyboard.press('ArrowRight',{delay:150});
    await page.keyboard.press('Enter',{delay:150});
    await page.waitForFunction(label=>{
      const rows=uzewebTextRows();
      return rows[0]==='Example Domain' && rows.some(text=>text.includes('documentation')) && rows[27].includes(label);
    },backendLabel,{timeout:90000});
    const websiteRows=await page.evaluate(()=>uzewebTextRows());
    await page.screenshot({path:path.join(output,'browser-website.png')});
    assert.ok(websiteRows.some(text=>text.includes('documentation')),'Expected real example.com page text');
    console.log('PASS: real UzeBus Escape, ArrowRight and Enter navigate to public HTTPS example.com');

    await page.keyboard.press('Control+l',{delay:150});
    await page.waitForFunction(()=>uzewebTextRows()[2]==='Enter URL:',null,{timeout:30000});
    await page.keyboard.type('example.comx',{delay:75});
    await page.keyboard.press('Backspace',{delay:100});
    await page.waitForFunction(()=>uzewebTextRows()[4]==='example.com',null,{timeout:30000});
    await page.keyboard.press('Enter',{delay:150});
    await page.waitForFunction(()=>uzewebTextRows()[0]==='Example Domain'&&!uzewebTextRows()[2].includes('Enter URL'),null,{timeout:60000});
    console.log('PASS: real Ctrl+L, direct ASCII typing, Backspace and Enter open a URL');

    let inlineWebsiteRows,svgWebsiteRows;
    if(backend==='chromium'){
      async function fixtureUrl(suffix){
        await page.keyboard.press('Control+l',{delay:150});
        await page.waitForFunction(()=>uzewebTextRows()[2]==='Enter URL:',null,{timeout:30000});
        const url=origin.replace('localhost','127.0.0.1')+suffix;
        // insertText for ':' is not a physical SDL/UzeBus key event.
        for(const character of url){
          if(character===':')await page.keyboard.press('Shift+Semicolon',{delay:120});
          else if(character==='/')await page.keyboard.press('Slash',{delay:120});
          else await page.keyboard.type(character,{delay:100});
        }
        await page.waitForFunction(url=>uzewebTextRows()[4]===url,url,{timeout:15000});
        await page.keyboard.press('Enter',{delay:150});
      }
      await fixtureUrl('/fixture/inline.html');
      await page.waitForFunction(()=>{
        const rows=uzewebTextRows();
        return rows[0]==='Inline image test' && rows.some(text=>text==='JavaScript text rendered on the server') &&
          rows.some(text=>text==='Above image: 64-column text stays sharp.') &&
          rows.some(text=>text==='Below image: text continues on this same screen.') &&
          rows.some(text=>text==='ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+-') && uzewebInlineMatches();
      },null,{timeout:120000});
      inlineWebsiteRows=await page.evaluate(()=>uzewebTextRows());
      await page.screenshot({path:path.join(output,'browser-inline-website.png')});
      console.log('PASS: actual Chromium HTML image with JavaScript and 64-column text above and below; all 4608 preview bytes match');
      await fixtureUrl('/fixture/vector.svg');
      await page.waitForFunction(()=>uzewebTextRows().some(text=>text.includes('Vector picture'))&&uzewebTextRows()[27]==='Chromium'&&uzewebInlineMatches(uzewebExpectedSvg),null,{timeout:120000});
      svgWebsiteRows=await page.evaluate(()=>uzewebTextRows());
      await page.screenshot({path:path.join(output,'browser-standalone-svg.png')});
      console.log('PASS: standalone bodyless SVG renders inline through real Chromium and AVR, all 4608 bytes match');
    }

    const runtime=await page.evaluate(s=>({state:Module._web_read_sram(s.browser_link_state),baud:Module._web_uart_baud(),metrics:Module.uzenetMetrics}),names);
    const status=await(await page.request.get(origin+'/fixture/status')).json();
    assert.equal(status.active_bridge_sessions,1);
    assert.equal(status.room_summary.open_matches,0);assert.equal(status.room_summary.running_matches,0);
    assert.ok(status.room_clients.some(client=>client.certificate));
    assert.ok(status.room_clients.every(client=>!client.rsvp_id && !client.tcp_gameplay));
    assert.equal(runtime.state,10);assert.equal(runtime.baud,9596);assert.deepEqual(errors,[]);
    await page.locator('#online').click();
    let cleanup;
    await waitUntil(async()=>{
      cleanup=await(await page.request.get(origin+'/fixture/status')).json();
      return cleanup.active_bridge_sessions===0 && cleanup.pending_bridge_sessions===0 && cleanup.temporary_device_codes===0 && cleanup.temporary_certificates===0;
    },'temporary bridge identity cleanup',20000);
    const report={passed:true,build:release.build,version:release.version,romBytes:rom.length,romSha256,
      actualWasm:true,actualAvr:true,realIdentity:true,realTlsRoom:true,regularAccountWithoutSsh:true,
      guestMode,backend,inlineWebsiteRows,svgWebsiteRows,
      pictureBytesCompared:expectedImage.length,inlinePictureBytesCompared:expectedInline.length,inlineMixedText:true,pictureRows:modes,joypad:true,uzebusKeyboard:true,directTyping:true,
      publicHttps:'https://example.com',homeRows,pictureRowsText:pictureRows,websiteRows,runtime,
      roomSummary:status.room_summary,temporaryIdentityCleanup:true,pageErrors:errors,
      elapsedSeconds:Math.round((Date.now()-started)/1000)};
    for(const name of ['browser-failure.json','browser-failure.png']) fs.rmSync(path.join(output,name),{force:true});
    fs.writeFileSync(path.join(output,'browser-result.json'),JSON.stringify(report,null,2)+'\n');
  } catch(error) {
    if(page) {
      const diagnostics=await page.evaluate(s=>({status:document.getElementById('status')?.textContent,network:document.getElementById('networkStatus')?.textContent,
        ready:Module._web_read_sram?.(s.browser_boot_ready),asset:Module._web_read_sram?.(s.browser_asset_loaded),state:Module._web_read_sram?.(s.browser_link_state),
        rows:window.uzewebTextRows?.(),metrics:Module.uzenetMetrics}),names).catch(()=>({}));
      fs.writeFileSync(path.join(output,'browser-failure.json'),JSON.stringify({message:error.message,diagnostics,pageErrors:errors},null,2)+'\n');
      await page.screenshot({path:path.join(output,'browser-failure.png')}).catch(()=>{});
    }
    throw error;
  } finally {
    if(browser) await browser.close();
    try {await stop(child);} finally {fs.rmSync(temporary,{recursive:true,force:true});}
  }
})().catch(error=>{console.error(error.message);process.exitCode=1;});
