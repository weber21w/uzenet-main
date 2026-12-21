// Two browser-local ROMs, real guest relay, no timer or state edits.
const fs=require('fs'),path=require('path'),assert=require('assert'),{chromium}=require('playwright');
const R=path.resolve(__dirname,'..'),D=path.resolve(process.argv[2]||path.join(R,'build/vs-fidelity-validation/browser-full'));fs.mkdirSync(D,{recursive:true});
const s={};for(const l of fs.readFileSync(path.join(R,'default/spi/MoleMania.sym'),'utf8').split('\n')){const v=l.trim().split(/\s+/);if(v.length===3)s[v[2].replace(/\.lto_priv\.\d+$/,'')]=parseInt(v[0],16)&4095;}
const b=fs.readFileSync(path.join(R,'build/vs-fidelity-validation/layout.bin'));
const o={net:b.readUInt16LE(0),seat:b.readUInt16LE(6),phase:b.readUInt16LE(12),frame:b.readUInt16LE(14),round:b.readUInt16LE(16),seconds:b.readUInt16LE(18),size:b.readUInt16LE(b.length-2)};
const rom=fs.readFileSync(path.join(R,'default/MOLEMANI.UZE'));
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--disable-background-timer-throttling','--disable-renderer-backgrounding','--mute-audio']});
 const pages=[],samples=[],errors=[];let finished=false,rematch=false,canceled=false,rejoined=false;
 const snap=p=>p.evaluate(()=>{const {s,o}=diag,u=x=>Module._web_read_sram(x),word=x=>u(x)|(u(x+1)<<8);return {screen:u(s.screen),net:u(s.net+o.net),seat:u(s.net+o.seat),phase:u(s.vs+o.phase),round:u(s.vs+o.round),seconds:word(s.vs+o.seconds),skill:[u(s.vs+o.phase+2),u(s.vs+o.phase+3)],frame:word(s.vs+o.frame),error:u(s.live_error),missed:u(s.live_missed),state:Array.from({length:o.size},(_,i)=>u(s.vs+i))};});
 const tap=async(p,k,delay=450)=>{await p.locator('canvas').focus();await p.keyboard.press(k,{delay});};
 try {
  for(let i=0;i<2;i++){
   const c=await browser.newContext(),p=await c.newPage();pages.push(p);p.on('pageerror',e=>errors.push(e.message));
   await p.goto('https://uzenet.us/try/');await p.waitForFunction(()=>window.Module&&Module.ready);
   await p.evaluate(diag=>window.diag=diag,{s,o});await p.locator('#rom').setInputFiles({name:'MOLEMANI.UZE',mimeType:'application/octet-stream',buffer:rom});
   await p.waitForFunction(()=>Module._web_read_sram(diag.s.live_enabled)&&Module._web_read_sram(diag.s.live_updates)>3,null,{timeout:180000});
   await p.evaluate(()=>{
    const {s,o}=diag,u=a=>Module._web_read_sram(a&4095),word=a=>u(a)|(u(a+1)<<8);
    window.renderHistory=[];window.firstMiss=null;let last=-1;
    const monitor=()=>{
     const updates=word(s.live_updates),missed=u(s.live_missed);
     if(!window.firstMiss&&(updates!==last||missed)){
      last=updates;
      const q={updates,missed,frame:word(s.vs+o.frame),busy:u(s.live_busy),stack:u(s.live_stack_free),
       state:Array.from({length:o.size},(_,i)=>u(s.vs+i)),
       sprites:Array.from({length:128},(_,i)=>u(s.mole_sprites+i)),
       net:Array.from({length:98},(_,i)=>u(s.net+i))};
      window.renderHistory.push(q);if(window.renderHistory.length>32)window.renderHistory.shift();
      if(missed)window.firstMiss=q;
     }
     requestAnimationFrame(monitor);
    };requestAnimationFrame(monitor);
   });
   await p.locator('#guest').click();await p.waitForFunction(()=>document.querySelector('#networkStatus').textContent.startsWith('Connected as'),null,{timeout:25000});
   await tap(p,'ArrowDown');await p.waitForTimeout(400);await tap(p,'Enter');
  }
  for(let i=0;i<540;i++){
   await pages[0].waitForTimeout(600);const q=await Promise.all(pages.map(snap));samples.push(q);
   if(i%10===0||q.some((v,j)=>v.phase!==samples.at(-2)?.[j].phase))console.log(JSON.stringify(q.map(({state,...status})=>status)));
   if(!q.every(x=>x.net!==5&&!x.error&&!x.missed)){
    for(let j=0;j<pages.length;j++)q[j].diagnostic=await pages[j].evaluate(()=>({
     net:Array.from({length:87},(_,i)=>Module._web_read_sram(diag.s.net+i)),
     status:document.querySelector('#networkStatus').textContent}));
    throw new Error('network or video error: '+JSON.stringify(q));
   }
   if(q.every(x=>x.phase===5&&x.round===1)){finished=true;break;}
   await Promise.all(pages.map(async(p,j)=>{
    if(q[j].net!==4)return;
    if(q[j].phase===1&&q[j].skill[q[j].seat]<6){await tap(p,'ArrowRight');return;}
    if(q[j].phase!==3){await tap(p,'Enter');return;}
    await tap(p,['ArrowUp','ArrowRight','ArrowDown','ArrowLeft'][(Math.floor(i/6)+j)%4],250);
    if(i%7===0)await tap(p,'s',250);if(i%11===0)await tap(p,'a',250);
   }));
  }
  assert(finished,'Full match did not finish');
  for(let i=0;i<15;i++){await Promise.all(pages.map(p=>tap(p,'Enter')));await pages[0].waitForTimeout(600);if((await Promise.all(pages.map(snap))).every(q=>q.phase===0)){rematch=true;break;}}
  assert(rematch,'rematch failed');
  await Promise.all(pages.map(async p=>{await p.keyboard.down(' ');await tap(p,'Enter',900);await p.keyboard.up(' ');}));
  for(let i=0;i<25;i++){await pages[0].waitForTimeout(600);if((await Promise.all(pages.map(snap))).every(q=>q.net===0)){canceled=true;break;}}
  assert(canceled,'cancel failed');await Promise.all(pages.map(p=>tap(p,'Enter')));
  for(let i=0;i<30;i++){await pages[0].waitForTimeout(600);if((await Promise.all(pages.map(snap))).every(q=>q.net===4)){rejoined=true;break;}}
  assert(rejoined,'rejoin failed');assert.deepEqual(errors,[]);
 } finally {
  for(let i=0;i<pages.length;i++)await pages[i].screenshot({path:path.join(D,'player-'+i+'.png')});
  const firstMissHistory=await Promise.all(pages.map(p=>p.evaluate(()=>({firstMiss:window.firstMiss,history:window.renderHistory}))));
  fs.writeFileSync(path.join(D,'verification.json'),JSON.stringify({passed:finished&&rematch&&canceled&&rejoined,full_unaccelerated_rounds:finished?2:0,rematch,canceled,rejoined,samples,firstMissHistory,errors,rom_sha256:require('crypto').createHash('sha256').update(rom).digest('hex')},null,2));
  await browser.close();
 }
})().catch(e=>{console.error(e);process.exitCode=1;});
