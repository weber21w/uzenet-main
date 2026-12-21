const fs=require('fs'),path=require('path'),assert=require('assert'),crypto=require('crypto');
const {chromium}=require(process.env.PLAYWRIGHT_MODULE || 'playwright');
const dirAt=process.argv.indexOf('--dir');
const out=dirAt<0?path.resolve(__dirname,'../default/releases/browser-20261026'):path.resolve(process.argv[dirAt+1]);
const manifest=JSON.parse(fs.readFileSync(out+'/manifest.json'));
const symbols=JSON.parse(fs.readFileSync(out+'/symbols.json'));
const staged=!process.argv.includes('--live');
const pad8=manifest.controller_bits===8,primaryKey=manifest.controller_layout==='nes'?'a':'q';
(async()=>{
 const browser=await chromium.launch({channel:process.env.PLAYWRIGHT_CHANNEL,headless:true,args:['--mute-audio','--disable-background-timer-throttling','--disable-renderer-backgrounding']});
 const errors=[],report={passed:false,staged,rom_sha256:manifest.sha256},pages=[];
 const read=p=>p.evaluate(s=>{const o={};for(const [k,v] of Object.entries(s))o[k]=Module._web_read_sram(v);o.frames=Module._main_web_frame_count();o.status=document.querySelector('#networkStatus').textContent;return o;},symbols);
 const tap=async(p,k)=>{await p.bringToFront();await p.locator('canvas').focus();await p.keyboard.press(pad8&&k==='s'?primaryKey:k,{delay:150});await p.waitForTimeout(300);};
 try{
  const context=await browser.newContext({viewport:{width:1100,height:1000}});
  if(staged){
   for(const file of ['index.html','library.js','sd-files.js'].filter(f=>fs.existsSync(out+'/'+f)))await context.route('**/try/'+(file==='index.html'?'':file)+'*',async route=>{
    const u=new URL(route.request().url());
    if(u.pathname!='/try/'+(file==='index.html'?'':file))return route.fallback();
    return route.fulfill({path:out+'/'+file,contentType:file.endsWith('.js')?'application/javascript':'text/html'});
   });
   await context.route('**/api/roms',route=>route.fulfill({json:{roms:[{...manifest,id:99999}]}}));
   await context.route('**/api/roms/99999/download',route=>route.fulfill({path:out+'/LINKAWAK.UZE',contentType:'application/octet-stream'}));
  }
  const p=await context.newPage();pages.push(p);p.on('pageerror',e=>errors.push(e.message));
  await p.goto(process.env.LADX_BROWSER_URL || 'https://uzenet.us/try/');await p.waitForFunction(()=>window.Module&&Module.ready);
  await p.waitForFunction(()=>!document.querySelector('#gameLibrary').disabled);
  const value=await p.locator('#gameLibrary option').evaluateAll(options=>options.find(o=>o.textContent.startsWith("Link's Awakening DX"))?.value);
  assert(value,'Published library entry missing');
  await p.locator('#gameLibrary').selectOption(value);await p.locator('#loadGame').click();
  await p.waitForFunction(()=>document.querySelector('#status').textContent.startsWith("Loaded Link's Awakening DX"),null,{timeout:60000});
  const files=await p.evaluate(async ({entries,format})=>{
   const indexed=format==='UZFILES2';
   const rom=indexed?Module.FS.readFile('/user/roms/LINKAWAK.UZE'):null;
   const view=indexed?new DataView(rom.buffer,rom.byteOffset,rom.byteLength):null;
   const result=[];
   let offset=65536;
   for(let i=0;i<entries.length;i++){
    const entry=entries[i];
    let b,name;
    if(indexed){
     const at=61964+i*16;
     name=String.fromCharCode(...rom.subarray(at,at+12)).replace(/\0+$/,'');
     const size=view.getUint32(at+12,true);
     b=rom.subarray(offset,offset+size);
     offset=Math.ceil((offset+size)/65536)*65536;
    }else{
     name=entry.name;
     b=Module.FS.readFile('/user/roms/'+name);
    }
    const h=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',b)),x=>x.toString(16).padStart(2,'0')).join('');
    result.push({name,size:b.length,sha256:h});
   }
   return result;
  },{entries:manifest.files,format:manifest.bundle_format});
  assert.deepStrictEqual(files,manifest.files);report.bundled_files=files.length;
  if(manifest.bundle_format!=='UZFILES2')report.installed_files=files.length;
  await p.waitForFunction(s=>Module._web_read_sram(s.live_enabled)===1&&Module._web_read_sram(s.screen)===0,symbols,{timeout:60000});
  if(symbols.title_mode!==undefined){
   await p.locator('canvas').screenshot({path:out+(staged?'/title-staged.png':'/title-live.png')});
   await tap(p,'ArrowDown');assert.equal((await read(p)).title_mode,1);
   await tap(p,'ArrowRight');assert.equal((await read(p)).title_mode,2);
   await tap(p,'ArrowDown');assert.equal((await read(p)).title_mode,3);
   assert.equal((await read(p)).link_role,0);
   await tap(p,'ArrowDown');assert.equal((await read(p)).title_mode,0);
   report.title_choices_verified=true;
   if(pad8){await p.locator('canvas').focus();await p.keyboard.press('s',{delay:150});await p.waitForTimeout(300);assert.equal((await read(p)).screen,0);report.later_snes_button_ignored=true;report.primary_key=primaryKey;}
  }
  await tap(p,'Enter');await p.waitForFunction(s=>Module._web_read_sram(s.screen)===1,symbols);
  await tap(p,'s');await p.waitForFunction(s=>Module._web_read_sram(s.screen)===2,symbols);
  await tap(p,'s');await tap(p,'Enter');await tap(p,'s');
  await p.waitForFunction(s=>Module._web_read_sram(s.screen)===4&&Module._web_read_sram(s.live_enabled)===1,symbols,{timeout:30000});
  await p.waitForTimeout(6000);
  for(let i=0;i<16;i++){
   let state=await read(p);if(state.opening_phase===3)break;
   if(state.opening_phase===2){await tap(p,'ArrowRight');await p.waitForTimeout(500);}else await tap(p,'s');
  }
  report.gameplay=await read(p);assert.equal(report.gameplay.opening_phase,3);assert.equal(report.gameplay.live_error,0);
  await tap(p,'ArrowRight');const before=await read(p);await p.waitForTimeout(1500);const after=await read(p);
  assert(after.frames>before.frames+30);assert.equal(after.live_error,0);assert.equal(after.music_underruns,0);
  if(symbols.exploration!==undefined){
   assert.equal((await read(p)).exploration,0);
   for(const expected of [1,0]){
    await p.locator('canvas').focus();await p.keyboard.down('Enter');await p.keyboard.press(pad8?primaryKey:'q',{delay:150});await p.keyboard.up('Enter');await p.waitForTimeout(300);
    assert.equal((await read(p)).exploration,expected);
   }
   report.exploration_toggle_verified=true;
  }
  if(manifest.files.some(f=>f.name==='D09.DAT')){
   const chord=async k=>{if(pad8)k=k==='w'?'ArrowUp':k==='q'?primaryKey:k;await p.locator('canvas').focus();await p.keyboard.down('Enter');await p.keyboard.press(k,{delay:150});await p.keyboard.up('Enter');};
   await chord('q');
   for(let m=0;m<10;m++){
    await chord('w');
    await p.waitForFunction(({s,m})=>Module._web_read_sram(s.interior)===240+m&&Module._web_read_sram(s.live_enabled)===1,{s:symbols,m},{timeout:60000});
    await p.waitForTimeout(500);
    const current=await read(p);assert.equal(current.live_error,0);assert.equal(current.music_underruns,0);
    if(m===0){
     const old=current.world_room;await chord('ArrowRight');
     await p.waitForFunction(({s,old})=>Module._web_read_sram(s.world_room)!==old&&Module._web_read_sram(s.live_enabled)===1,{s:symbols,old},{timeout:30000});
     await p.waitForTimeout(500);await p.locator('canvas').screenshot({path:out+'/dungeon-browser.png'});
    }
   }
   await chord('w');
   await p.waitForFunction(s=>Module._web_read_sram(s.interior)===0&&Module._web_read_sram(s.world_room)===162&&Module._web_read_sram(s.live_enabled)===1,symbols,{timeout:60000});
   const current=await read(p);assert.equal(current.live_error,0);assert.equal(current.music_underruns,0);
   report.dungeon_sets_verified=10;report.dungeon_return_verified=true;
  }
  report.frames_advanced=after.frames-before.frames;
  await p.locator('canvas').screenshot({path:out+(staged?'/browser-staged.png':'/browser-live.png')});
  assert(!errors.length,errors.join('\n'));report.errors=errors;report.passed=true;
 }finally{
  fs.writeFileSync(out+(staged?'/browser-staged.json':'/browser-live.json'),JSON.stringify(report,null,2));
  await browser.close();console.log(JSON.stringify(report));
 }
})().catch(e=>{console.error(e);process.exitCode=1;});
