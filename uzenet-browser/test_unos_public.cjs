const fs=require('fs'),assert=require('assert/strict');
const {chromium}=require('../build/browser-test-deps/node_modules/playwright');
(async()=>{
 const base=process.env.UNOS_RELEASE_DIR||'build/unos-stream/release';
 const expected=JSON.parse(fs.readFileSync(base+'/release.json'));
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio']});
 const page=await browser.newPage({viewport:{width:1100,height:1000}}),errors=[];
 page.on('pageerror',e=>errors.push(e.message));
 try{
  await page.goto('https://uzenet.us/try/unos/');
  await page.waitForFunction(()=>typeof Module!=='undefined' && Module.ready);
  await page.waitForFunction(()=>document.querySelector('#status').textContent.startsWith('Loaded UzenetOS'),null,{timeout:180000});
  const rom=await page.evaluate(async()=>{
   const data=Module.FS.readFile('/user/roms/UNOS.UZE');
   const hash=await crypto.subtle.digest('SHA-256',data);
   return {bytes:data.length,sha256:Array.from(new Uint8Array(hash),b=>b.toString(16).padStart(2,'0')).join(''),weighted:!!(data[0x19c]&4)};
  });
  assert.equal(rom.sha256,expected.sha256);assert.equal(rom.bytes,expected.bytes);assert.ok(rom.weighted);
  assert.deepEqual(errors,[]);
  await page.screenshot({path:base+'/public-page.png'});
  fs.writeFileSync(base+'/public-result.json',JSON.stringify(rom,null,2));
  console.log('PASS: public UNOS page/WASM, automatic library download, build '+expected.build+' checksum and weighted hint',rom);
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
