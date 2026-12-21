/* Two independent guest sessions on the live Room service. */
const fs=require('fs'),path=require('path'),assert=require('assert');
const {chromium}=require('C:/Users/lwebe/.cache/codex-runtimes/codex-primary-runtime/dependencies/node/node_modules/playwright');
const out=path.resolve('default/browser-peer-test'),sym=JSON.parse(fs.readFileSync(out+'/symbols.json'));
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio','--disable-background-timer-throttling','--disable-renderer-backgrounding','--disable-backgrounding-occluded-windows']});
 const pages=[],report={passed:false,states:[]};
 const state=p=>p.evaluate(s=>{const r={};for(const [k,a] of Object.entries(s))r[k]=Module._web_read_sram(a);r.serial=Array.from({length:42},(_,i)=>Module._web_read_sram(s.net_serial+i));r.frames=Module._main_web_frame_count();r.peer=Array.from({length:5},(_,i)=>Module._web_read_sram(s.link_peer+i));r.position=Array.from({length:6},(_,i)=>Module._web_read_sram(s.actors+i));r.network=Array.from({length:48},(_,i)=>Module._web_read_sram(s.net+i));r.status=document.querySelector('#networkStatus').textContent;r.uart=Module._web_uart_diagnostic();return r;},sym);
 const tap=async(p,key)=>{await p.bringToFront();await p.locator('canvas').focus();await p.keyboard.press(key,{delay:120});await p.waitForTimeout(220);};
 try{
  for(let i=0;i<2;i++){
   const context=await browser.newContext({viewport:{width:1100,height:900}}),p=await context.newPage();pages.push(p);
   await p.goto('https://uzenet.us/try/');await p.waitForFunction(()=>Module.ready);
   await p.waitForFunction(()=>document.querySelector('#gameLibrary option[value="26"]'));
   await p.locator('#gameLibrary').selectOption('26');await p.locator('#loadGame').click();
   await p.waitForFunction(()=>document.querySelector('#status').textContent.startsWith("Loaded Link's Awakening DX"));
   await p.locator('#guest').click();await p.waitForFunction(()=>/Connected|Online/.test(document.querySelector('#networkStatus').textContent),null,{timeout:30000});
   await p.waitForFunction(s=>Module._web_read_sram(s.live_enabled)&&Module._web_read_sram(s.screen)===0,sym);
   await tap(p,'ArrowUp');assert.equal((await state(p)).title_mode,3);
   await tap(p,'Enter');await tap(p,'s');await tap(p,'s');await tap(p,'Enter');await tap(p,'s');
   await p.waitForFunction(s=>Module._web_read_sram(s.screen)===4&&Module._web_read_sram(s.live_enabled),sym,{timeout:30000});
   await p.waitForTimeout(5000);
   for(let j=0;j<40;j++){
    const st=await state(p);if(st.opening_phase===3&&!st.dialogue)break; if(st.opening_phase===6){await p.waitForTimeout(500);continue;}
    await tap(p,st.opening_phase===2?'ArrowRight':'s');
   }
   assert.equal((await state(p)).opening_phase,3);
   await tap(p,'ArrowDown');
   console.log('ENTER',i,JSON.stringify(await state(p)));
  }
  await pages[0].bringToFront();await pages[0].locator('canvas').focus();await pages[0].keyboard.down('ArrowLeft');await pages[0].waitForTimeout(500);await pages[0].keyboard.up('ArrowLeft');await pages[0].keyboard.down('ArrowDown');await pages[0].waitForTimeout(650);await pages[0].keyboard.up('ArrowDown');
  for(let t=0;t<20;t++){
   await pages[0].waitForTimeout(1000);const states=await Promise.all(pages.map(state));report.states.push(states);
   console.log(t,JSON.stringify(states));
   assert(states.every(s=>s.net_phase===6&&!s.live_error),'Connection failed during observation');
   if(states.every(s=>s.link_ready&&s.link_named&&s.link_peer_age<90&&s.peer[1]===254)){
    assert(Math.abs(states[0].position[1]-states[1].position[1])>=16,'Players must be visibly separated');
    assert(states.every((s,i)=>s.peer[2]===states[1-i].position[0]&&s.peer[3]===states[1-i].position[1]),'Peer coordinates must match the other player');
    report.passed=true;
   }
  }
  assert(report.passed,'Joined clients did not exchange visible-room poses');
 }finally{
  for(let i=0;i<pages.length;i++)await pages[i].screenshot({path:out+`/peer-${i}.png`}).catch(()=>{});
  fs.writeFileSync(out+'/results.json',JSON.stringify(report,null,2));await browser.close();
 }
})().catch(e=>{console.error(e);process.exitCode=1;});



