/* Run 2 or 4 real website emulators, with guest matchmaking. */
const {chromium}=require('playwright');
const fs=require('fs'),path=require('path'),assert=require('assert'),crypto=require('crypto');
const root=path.resolve(__dirname,'..'),count=Number(process.env.PLAYERS||2),out=path.join(root,`build/browser-visuals-${count}`);
fs.mkdirSync(out,{recursive:true});
const symbols={};
for(const line of fs.readFileSync(path.join(root,'build/ZOMBNET.map'),'utf8').split('\n')){
 const m=line.match(/^\s+0x([0-9a-f]+)\s+(\w+)\s*$/i);if(m)symbols[m[2]]=parseInt(m[1],16)&4095;
}
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio','--disable-background-timer-throttling','--disable-renderer-backgrounding','--disable-backgrounding-occluded-windows']});
 const pages=[],errors=[];let observedRemote=false,sharedPickups=false;const moved=new Set();
 const state=p=>p.evaluate(()=>({world:Array.from({length:400},(_,i)=>Module._web_read_sram((sym.world+i)&4095)),net:Array.from({length:16},(_,i)=>Module._web_read_sram((sym.znet+i)&4095)),serial:Array.from({length:42},(_,i)=>Module._web_read_sram((sym.un_uart+i)&4095)),uart:Module._web_uart_diagnostic(),metrics:Module.uzenetMetrics,status:document.querySelector('#networkStatus').textContent}));
 try{
  for(let i=0;i<count;i++){
   const context=await browser.newContext({viewport:{width:1000,height:900}}),p=await context.newPage();pages.push(p);
   p.on('pageerror',e=>errors.push(String(e)));
   if(process.env.CANDIDATE)await p.route(/\/cuzebox[^/]*\.(js|wasm)(\?.*)?$/,route=>{const n=/\.js(\?|$)/.test(route.request().url())?'cuzebox.js':'cuzebox.wasm';return route.fulfill({path:path.join(root,'build/web-candidate',n),contentType:n.endsWith('.js')?'application/javascript':'application/wasm'});});
   await p.addInitScript(()=>{
    const get=HTMLCanvasElement.prototype.getContext;
    HTMLCanvasElement.prototype.getContext=function(kind,options){return get.call(this,kind,/webgl/.test(kind)?{...options,preserveDrawingBuffer:true}:options);};
   });
   await p.goto('https://uzenet.us/try/');await p.waitForFunction(()=>Module.ready);
   await p.evaluate(s=>window.sym=s,symbols);
   if(process.env.PUBLIC==='1'){
    await p.waitForFunction(()=>document.querySelector('#gameLibrary option[value="18"]'));
    await p.locator('#gameLibrary').selectOption('18');
    assert.match(await p.locator('#gameLibrary option:checked').textContent(),/Zombienator Uzenet.*build 10/);
    await p.locator('#loadGame').click();await p.waitForFunction(()=>document.querySelector('#status').textContent.startsWith('Loaded Zombienator Uzenet'));
   }else await p.locator('#rom').setInputFiles(path.join(root,'default/ZOMBNET.UZE'));
   await p.waitForTimeout(5000);
   assert.equal(await p.evaluate(()=>Module._web_read_sram(sym.z_storage_ready)),1,'Storage checked before joining');
   await p.screenshot({path:path.join(out,`boot-${i}.png`)});
   await p.locator('#guest').click();
   await p.waitForFunction(()=>/Connected|Online/.test(document.querySelector('#networkStatus').textContent),null,{timeout:30000});
  }
  for(const p of pages){
   await p.locator('canvas').focus();await p.keyboard.press('ArrowUp',{delay:150});if(count===2){await p.waitForTimeout(250);await p.keyboard.press('ArrowUp',{delay:150});}
   await p.waitForTimeout(400);await p.keyboard.press('Enter',{delay:150});
  }
  for(const p of pages)await p.evaluate(()=>{
    window.visual={samples:0,black:0,min:100000,examples:[]};
    const src=document.querySelector('canvas'),c=document.createElement('canvas');c.width=132;c.height=200;
    const ctx=c.getContext('2d',{willReadFrequently:true});
    function inspect(){
      if(Module._web_read_sram(sym.znet+12)===4){
        ctx.drawImage(src,0,0,132,200);const d=ctx.getImageData(0,0,132,200).data;
        let lit=0;for(let j=0;j<d.length;j+=4)if(d[j]+d[j+1]+d[j+2]>40)lit++;
        visual.samples++;visual.min=Math.min(visual.min,lit);
        if(lit<100){visual.black++;if(visual.examples.length<8)visual.examples.push({frame:Module._web_read_sram(sym.znet),lit});}
      }requestAnimationFrame(inspect);
    }requestAnimationFrame(inspect);
  });
  for(let t=0;t<75;t++){
   await pages[0].waitForTimeout(1000);
   const states=await Promise.all(pages.map(state));console.log(t,JSON.stringify(states));
   if(states.some(s=>s.net[12]===6))throw Error('Network failure');
   if(t===0){
    const display=await pages[0].evaluate(()=>({lines:Module._web_read_sram(sym.render_lines_count),hud:Module._web_read_sram(sym.screenSections+2),field:Module._web_read_sram(sym.screenSections+17),tiles:Array.from({length:22},(_,i)=>Module._web_read_sram(sym.vram+i))}));
    assert.equal(display.lines,200);assert.equal(display.hud,8);assert.equal(display.field,192);
    for(const x of [0,1,2])assert.equal(display.tiles[x],14,'Life hat beside ammo');
    await pages[0].screenshot({path:path.join(out,'hud.png')});
    fs.writeFileSync(path.join(out,'display.json'),JSON.stringify(display,null,2));
   }
   if(states.every(s=>s.net[12]===4)){
    for(const s of states){assert(s.world[79]<=100,'Flame ammo within cap');assert.equal(s.world[80],4,'Flame delay constant');}
    const host=states.find(s=>s.net[14]===0);
    if(host){
      const active=Array.from({length:10},(_,i)=>i).filter(i=>host.world[306+i*7+4]);
      sharedPickups ||= active.length>=3 && active.every(i=>states.every(s=>JSON.stringify(s.world.slice(306+i*7,313+i*7))===JSON.stringify(host.world.slice(306+i*7,313+i*7))));
    }
    observedRemote ||= states.every(s=>s.world[81+8]&3);
    for(let i=0;i<count;i++){
     const x=states[i].world[1]+256*states[i].world[2];
     if(x!==72+10*states[i].net[14])moved.add(i);
     if(t%4===1){await pages[i].keyboard.press('Enter',{delay:100});await pages[i].keyboard.down('ShiftRight');}
     if(t%6===1){await pages[i].keyboard.up('ArrowLeft');await pages[i].keyboard.down('ArrowRight');}
     if(t%6===4){await pages[i].keyboard.up('ArrowRight');await pages[i].keyboard.down('ArrowLeft');}
    }
   }
   if(t>=20 && sharedPickups && states.every(s=>s.net[12]===4 && (s.net[0]+256*s.net[1])>=300 && (s.net[4]+256*s.net[5])>=100)){
    for(let i=0;i<pages.length;i++)await pages[i].screenshot({path:path.join(out,`playing-${i}.png`)});
    const visuals=await Promise.all(pages.map(p=>p.evaluate(()=>visual)));
    fs.writeFileSync(path.join(out,'visual.json'),JSON.stringify(visuals,null,2));
    for(const v of visuals){assert(v.samples>=500);assert.equal(v.black,0,'No black frames during active play');}
    const p=pages[0];await p.keyboard.down('Tab');await p.keyboard.press('Enter',{delay:200});await p.keyboard.up('Tab');
    await p.waitForFunction(()=>Module._web_read_sram(sym.znet+12)===6);
    await p.waitForTimeout(500);await p.screenshot({path:path.join(out,'cancelled.png')});
    await p.keyboard.press('Enter',{delay:150});
    await p.waitForFunction(()=>Module._web_read_sram(sym.znet+12)===0);
    assert(sharedPickups,'Shared gas-can slots reached every client');assert.deepEqual(errors,[]);assert(observedRemote,'Remote player states arrived');assert.equal(moved.size,count,'Every local player moved');
    fs.writeFileSync(path.join(out,'results.json'),JSON.stringify({passed:true,players:count,candidate_browser:!!process.env.CANDIDATE,public_catalog:process.env.PUBLIC==='1',shared_pickups_seen:sharedPickups,remote_players_seen:observedRemote,players_moved:moved.size,server:'uzenet.us',rom_sha256:crypto.createHash('sha256').update(fs.readFileSync(path.join(root,'default/ZOMBNET.UZE'))).digest('hex'),startup_storage_checked:true,cancel_return_passed:true,states,errors},null,2));return;
   }
  }
  throw Error('No sustained online play');
 }finally{
  for(let i=0;i<pages.length;i++){
   console.log('FINAL',i,JSON.stringify(await state(pages[i]).catch(()=>({}))));
   await pages[i].screenshot({path:path.join(out,`final-${i}.png`)}).catch(()=>{});
  }
  await browser.close();
 }
})().catch(e=>{console.error(e);process.exitCode=1;});
