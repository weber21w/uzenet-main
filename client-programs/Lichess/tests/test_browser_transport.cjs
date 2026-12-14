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
  const {symbols}=await (await page.request.get(new URL('/test/info',url).href)).json();
  await page.evaluate(s=>window.sym=s,symbols);
  const mem=async(name,n=1)=>page.evaluate(({name,n})=>Array.from({length:n},(_,i)=>Module._web_read_sram(sym[name]+i)),{name,n});
  const frames=async n=>{const f=await page.evaluate(()=>Module._main_web_frame_count());await page.waitForFunction(t=>Module._main_web_frame_count()>=t,f+n,{timeout:30000});};
  const press=async key=>{await page.locator('canvas').focus();await page.keyboard.press(key,{delay:100});await frames(10);};
  const ready=async fn=>page.waitForFunction(fn,null,{timeout:45000});
  await page.locator('#gameLibrary').selectOption('41');await page.locator('#loadGame').click();
  await page.waitForFunction(()=>document.querySelector('#status').textContent.startsWith('Loaded Lichess'));
  await ready(()=>Module._web_read_sram(sym.uzenet_step)===3);
  assert.deepEqual(await mem('uzenet_error'),[1]);
  const title=await page.locator('canvas').screenshot();
  await frames(120);
  assert.deepEqual(await page.locator('canvas').screenshot(),title,'idle title has no flicker or partial logo');
  fs.writeFileSync(path.join(out,'title.png'),title);
  await page.locator('#guest').click();
  await page.waitForFunction(()=>document.querySelector('#networkStatus').textContent.includes('Lichess is online'));
  await press('Enter');
  await ready(()=>Module._web_read_sram(sym.cursor_position)===0x64&&Module._web_read_sram(sym.uzenet_step)===2);
  await frames(30);
  await press('s');await press('ArrowUp');await press('ArrowUp');await press('s');
  await ready(()=>Module._web_read_sram(sym.board+28)===1&&Module._web_read_sram(sym.board+36)===9&&!Module._web_read_sram(sym.pending_move));
  assert.deepEqual(await mem('move_count',2),[2,0]);
  await frames(10);await page.locator('canvas').screenshot({path:path.join(out,'moves-confirmed.png')});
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
   state:window.sym&&Object.fromEntries(['uzenet_step','uzenet_error','cursor_position','local_side','event_flags','game_finished'].map(n=>[n,Module._web_read_sram(sym[n])])),metrics:Module.uzenetMetrics})).catch(()=>({})));
  throw e;
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exit(1);});
