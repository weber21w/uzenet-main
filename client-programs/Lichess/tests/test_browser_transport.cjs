const {chromium}=require('playwright');
const fs=require('fs'), path=require('path'), assert=require('assert');
(async()=>{
 const [url,out]=process.argv.slice(2);
 const browser=await chromium.launch({headless:true,args:['--no-sandbox','--disable-dev-shm-usage']});
 const page=await browser.newPage({viewport:{width:1100,height:1000}});
 const errors=[];
 page.on('pageerror',e=>errors.push(e.message));
 try{
  await page.goto(url);
  await page.waitForFunction(()=>Module.ready);
  // Finish emulator startup before installing the test cartridge.
  await page.evaluate(()=>Module._mainui_debug_set_paused?.(0));
  const boot=await page.evaluate(()=>Module._main_web_frame_count());
  await page.waitForFunction(f=>Module._main_web_frame_count()>f+120,boot);
  const {symbols,promotion_rounds,human,direct_challenge,guest_human,ai_level,unlimited,disconnect_test}=await (await page.request.get(new URL('/test/info',url).href)).json();
  await page.evaluate(s=>window.sym=s,symbols);
  const mem=async(name,n=1)=>page.evaluate(({name,n})=>Array.from({length:n},(_,i)=>Module._web_read_sram(sym[name]+i)),{name,n});
  const frames=async n=>{const f=await page.evaluate(()=>Module._main_web_frame_count());await page.waitForFunction(t=>Module._main_web_frame_count()>=t,f+n,{timeout:30000});};
  const press=async key=>{await page.locator('canvas').focus();await page.keyboard.press(key,{delay:100});await frames(10);};
  const ready=async fn=>page.waitForFunction(fn,null,{timeout:45000});
  await page.locator('#gameLibrary').selectOption('41');await page.locator('#loadGame').click();
  await page.waitForFunction(()=>document.querySelector('#status').textContent.startsWith('Loaded Lichess'));
  await page.evaluate(()=>Module._mainui_debug_set_paused?.(0));
  await ready(()=>Module._web_read_sram(sym.uzenet_step)===3);
  assert.deepEqual(await mem('uzenet_error'),[1]);
  // Exercise START from the setup menu, even if the launcher already opened
  // the connection-error page, whose retry control is A rather than START.
  if((await mem('vram',1120))[26+14*40]!==134)await press('Tab');
  await ready(()=>Module._web_read_sram(sym.vram+26+14*40)===134);
  const title=await page.locator('canvas').screenshot();
  await frames(120);
  assert.deepEqual(await page.locator('canvas').screenshot(),title,'idle title has no flicker or partial logo');
  fs.writeFileSync(path.join(out,'title.png'),title);
  if(direct_challenge){
   await press('ArrowRight');await press('ArrowRight');await press('ArrowDown');await press('s');
   await ready(()=>Module._web_read_sram(sym.vram+5+11*40)===141);
   await press('s');await press('ArrowRight');await press('s');
   await page.locator('canvas').screenshot({path:path.join(out,'challenge-keyboard.png')});
   await press('Enter');await press('ArrowDown');await press('ArrowLeft');await press('ArrowLeft');
   await press('ArrowDown');for(let i=0;i<7;i++)await press('ArrowLeft');
   await press('ArrowDown');for(let i=0;i<2;i++)await press('ArrowLeft');
  }else if(human)await press('ArrowRight');
  else if(ai_level>1||unlimited){
   await press('ArrowDown');
   for(let i=1;i<ai_level;i++)await press('ArrowRight');
   if(unlimited){await press('ArrowDown');for(let i=1;i<9;i++)await press('ArrowRight');}
  }
  await frames(10);await page.locator('canvas').screenshot({path:path.join(out,'selected-options.png')});
  await page.locator(human&&!guest_human?'#online':'#guest').click();
  await page.waitForFunction(()=>document.querySelector('#networkStatus').textContent.includes('Lichess is online'));
  await press('Enter');
  await ready(()=>Module._web_read_sram(sym.cursor_position)===0x64&&Module._web_read_sram(sym.uzenet_step)===2);
  await frames(30);
  if(promotion_rounds.length){
   async function square(name){
    const file=name.charCodeAt(0)-97,row=8-Number(name[1]);
    const [position]=await mem('cursor_position');
    for(let r=position>>4;r!==row;r+=row>r?1:-1)await press(row>r?'ArrowDown':'ArrowUp');
    for(let f=position&7;f!==file;f+=file>f?1:-1)await press(file>f?'ArrowRight':'ArrowLeft');
    await press('s');
   }
   for(let i=0;i<promotion_rounds.length;i++){
    const uci=promotion_rounds[i][0];
    await square(uci.slice(0,2));await square(uci.slice(2,4));
    if(uci.length===5)await press('s'); // Queen is the default promotion choice.
    await page.waitForFunction(plies=>(Module._web_read_sram(sym.move_count)|(Module._web_read_sram(sym.move_count+1)<<8))===plies&&!Module._web_read_sram(sym.pending_move),(i+1)*2,{timeout:15000});
    // move_count changes before log_move's VSync and scrolling finish.
    await frames(10);
    if(i===12){
     const board=await mem('board',64);
     assert.equal(board[56],5);assert.equal(board[7],13);
     await frames(15);await page.locator('canvas').screenshot({path:path.join(out,'promotions-confirmed.png')});
     assert.equal((await mem('vram',1120))[36+25*40],192);
    }
    if(i>=13){
     const vram=await mem('vram',1120);
     assert.equal(vram[36+25*40],0,'ordinary move has no stale promotion marker');
     assert.equal(vram[36+24*40],0,'both ordinary moves clear the marker');
     assert.equal(vram[28+25*40],0,'Black row has no stale White move number');
    }
   }
   await frames(15);await page.locator('canvas').screenshot({path:path.join(out,'moves-after-promotion.png')});
   console.log('PASS: both colors promote after 24 plies, later scrolling moves have no stale glyph');
  }else{
   await press('s');await press('ArrowUp');await press('ArrowUp');await press('s');
   await ready(()=>Module._web_read_sram(sym.board+28)===1&&Module._web_read_sram(sym.board+36)===9&&!Module._web_read_sram(sym.pending_move));
   assert.deepEqual(await mem('move_count',2),[2,0]);
  }
  const border=await mem('vram',1120);
  if(unlimited){assert.equal(border[31],197);assert.equal(border[33],200);}
  else{
   const before=await mem('white_seconds',2);const seconds=before[0]+256*before[1];
   await frames(75);const after=await mem('white_seconds',2);
   assert(after[0]+256*after[1]<seconds,'active clock ticks between server snapshots');
  }
  for(let y=2;y<26;y++)assert.equal(border[y*40+2],0,'no rank coordinates');
  for(let x=3;x<27;x++)assert.equal(border[40+x],0,'no file coordinates');
  await frames(10);await page.locator('canvas').screenshot({path:path.join(out,'moves-confirmed.png')});
  if(disconnect_test){
   await page.locator('#online').click();
   if(!human)await page.waitForFunction(async()=>{
    const info=await(await fetch('/test/info')).json();return info.requests.some(x=>x.endsWith('/resign'));
   });
   else{
    await frames(30);const info=await(await page.request.get(new URL('/test/info',url).href)).json();
    assert(!info.requests.some(x=>x.endsWith('/resign')),'disconnect cannot resign a human game');
   }
   console.log('PASS: browser disconnect cleanup for '+(human?'Human':'AI'));return;
  }
  await press('Tab');await press('ArrowDown');await press('s');
  await frames(10);await page.locator('canvas').screenshot({path:path.join(out,'resign-confirm.png')});
  let info=await (await page.request.get(new URL('/test/info',url).href)).json();
  assert(!info.requests.some(x=>x.endsWith('/resign')));
  await press('ArrowDown');await press('s');
  await ready(()=>Module._web_read_sram(sym.game_finished)===1);
  await frames(30);await page.locator('canvas').screenshot({path:path.join(out,'game-ended.png')});
  assert.deepEqual(errors,[]);
  console.log('PASS: browser title stable, guest connection after timeout, e2e4/e7e5, confirmed resignation');
 }catch(e){
  await page.screenshot({path:path.join(out,'failure.png')}).catch(()=>{});
  console.error(await page.evaluate(()=>({network:document.querySelector('#networkStatus').textContent,
   paused:Module._mainui_debug_is_paused?.(),frame_count:Module._main_web_frame_count(),state:window.sym&&Object.fromEntries(['uzenet_step','uzenet_error','cursor_position','local_side','event_flags','game_finished'].map(n=>[n,Module._web_read_sram(sym[n])])),metrics:Module.uzenetMetrics})).catch(()=>({})));
  throw e;
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exit(1);});
