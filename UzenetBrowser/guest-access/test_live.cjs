/* Live guest access, actual AVR renderer and public immutable assets. */
const assert=require('node:assert/strict'),fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto');
const {execFileSync}=require('node:child_process');
const root=path.resolve(__dirname,'..'),out=path.join(__dirname,'live-proof');fs.mkdirSync(out,{recursive:true});
const {chromium}=require(path.join(root,'../build/browser-test-deps/node_modules/playwright'));
const names={};for(const line of execFileSync('avr-nm',['-n',path.join(root,'default/UZEBROWS.elf')],{encoding:'utf8'}).split('\n')){
 const p=line.trim().split(/\s+/);if(p.length===3&&parseInt(p[0],16)>=0x800000)names[p[2]]=parseInt(p[0],16)-0x800000;
}
const font=Array.from(fs.readFileSync(path.join(root,'firmware/font6x8.inc'),'utf8').matchAll(/\{((?:0x[0-9a-f]+,?\s*){8})\}/gi),m=>m[1].match(/0x[0-9a-f]+/gi).map(Number));
const expected=JSON.parse(execFileSync(path.join(root,'web-preview/.venv/bin/python'),['-c',"import sys,json;sys.path.insert(0,sys.argv[1]);from server import encode_image;from backends import demo_image;d=encode_image(demo_image(),64,0);print(json.dumps([b for y in range(64) for b in d[y]]))",path.join(root,'server')],{encoding:'utf8'}));
(async()=>{
 const browser=await chromium.launch({headless:true,args:['--mute-audio','--disable-background-timer-throttling','--disable-renderer-backgrounding']});
 let page;const errors=[];
 try{
  const context=await browser.newContext({viewport:{width:1200,height:1050}});page=await context.newPage();page.on('pageerror',e=>errors.push(e.message));
  await page.goto('https://uzenet.us/try/browser/',{waitUntil:'domcontentloaded'});
  await page.waitForFunction(()=>Module.ready&&Module.browserLoaded,null,{timeout:90000});
  await page.waitForFunction(n=>Module._web_read_sram(n.browser_boot_ready)===1,names,{timeout:90000});
  assert.equal(await page.locator('input[type=checkbox]').count(),0);
  const response=await page.request.get('https://uzenet.us/api/me');assert.equal(response.status(),401,'This proof must use an anonymous context');
  await page.evaluate(({n,expected,font})=>{
   const glyphs=new Map();font.forEach((b,i)=>glyphs.set(b.join(','),String.fromCharCode(32+i)));
   window.browserProof=()=>{
    const modes=Array.from({length:28},(_,r)=>Module._web_read_sram(n.browser_rows+r*5)&7);
    const first=modes.indexOf(5);if(first<1||modes.filter(m=>m===5).length!==8)return false;
    const base=0x4000+first*8*72,bytes=Array.from({length:expected.length},(_,i)=>Module._web_read_spiram(base+i));
    for(let i=Module._web_read_sram(n.cursor_count)-1;i>=0;i--){const at=n.cursor_saved+i*6,a=Module._web_read_sram(at)|(Module._web_read_sram(at+1)<<8);for(let j=0;j<Module._web_read_sram(at+2);j++){const offset=a+j-base;if(offset>=0&&offset<bytes.length)bytes[offset]=Module._web_read_sram(at+3+j);}}
    if(bytes.some((v,i)=>v!==expected[i]))return false;
    const rows=modes.map((mode,r)=>{
     if(mode!==7)return '';let text='';for(let c=0;c<64;c++){const glyph=[];for(let y=0;y<8;y++){let v=0;for(let x=0;x<6;x++){const pixel=c*6+x;v=(v<<1)|((Module._web_read_spiram((r*8+y)*48+(pixel>>3))>>(7-(pixel&7)))&1);}glyph.push(v);}text+=glyphs.get(glyph.join(','))||glyphs.get(glyph.map(v=>v^63).join(','))||'?';}return text.trimEnd();
    });
    if(rows[0]!=='Uzenet Browser'||!rows.some(t=>t.includes('64 column text'))||!rows.some(t=>t.includes('Visit example.com'))||rows[27]!=='Chromium')return false;
    return {modes,rows,inlinePictureBytesCompared:bytes.length,state:Module._web_read_sram(n.browser_link_state),baud:Module._web_uart_baud()};
   };
  },{n:names,expected,font});
  await page.locator('#guestOnline').click();
  await page.waitForFunction(()=>document.getElementById('networkStatus').textContent.startsWith('Connected as Guest'),null,{timeout:30000});
  await page.waitForFunction(()=>browserProof(),null,{timeout:180000});
  const proof=await page.evaluate(()=>browserProof());assert.equal(proof.state,10);assert.equal(proof.baud,9596);assert.deepEqual(errors,[]);
  await page.screenshot({path:path.join(out,'guest-inline-browser.png')});
  const result={passed:true,anonymous:true,actualWasm:true,actualAvr:true,backend:'Chromium',noBrowserAgreement:true,...proof,pageErrors:errors,verifiedAt:new Date().toISOString()};
  fs.writeFileSync(path.join(out,'result.json'),JSON.stringify(result,null,2)+'\n');
  await page.locator('#online').click();await page.waitForFunction(()=>document.getElementById('online').textContent==='Connect browser');
  console.log('PASS: anonymous live guest, actual AVR/WASM, 4608 inline image bytes, 64-column text above/below, Chromium and normal disconnect');
 }catch(e){if(page)await page.screenshot({path:path.join(out,'failure.png')}).catch(()=>{});throw e;}
 finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
