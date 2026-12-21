/* Live CUzeboxEX regression using isolated guest browser contexts. */
const {chromium}=require('playwright');
const fs=require('fs'),path=require('path'),assert=require('assert');
const root=path.resolve(__dirname,'..'),input=path.join(root,'build/ready-lobby'),out=path.join(root,'build/display-status');
const symbols={};
for(const line of fs.readFileSync(path.join(input,'midi-symbols.txt'),'utf8').split('\n')){
 const v=line.trim().split(/\s+/);if(v.length===3)symbols[v[2].split('.')[0]]=parseInt(v[0],16)&4095;
}
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio','--disable-background-timer-throttling','--disable-renderer-backgrounding','--disable-backgrounding-occluded-windows']});
 const pages=[],errors=[];
 async function state(p){return p.evaluate(()=>Object.fromEntries(['uzenet_active','uzenet_network_mask','uzenet_local_mask','playerslots','mb_net_error','mb_net_frame','gamestate','guistate'].map(n=>[n,read(n)])));}
 async function boot(i){
  const ctx=await browser.newContext({viewport:{width:1100,height:900}}),p=await ctx.newPage();pages.push(p);
  p.on('pageerror',e=>errors.push(String(e)));
  await p.goto('https://uzenet.us/try/?display-status=1');await p.waitForFunction(()=>Module.ready);
  await p.evaluate(s=>{window.sym=s;window.read=n=>Module._web_read_sram(sym[n]);},symbols);
  await p.locator('#rom').setInputFiles(path.join(input,'MGABMBER.UZE'));
  await p.locator('#guest').click();
  await p.waitForFunction(()=>document.querySelector('#networkStatus').textContent.includes('Connected'),null,{timeout:30000});
  assert.match(await p.evaluate(()=>Module.uzenetPlayerName),/^Guest/);
  await p.waitForTimeout(18000);
  await p.screenshot({path:path.join(out,'browser-title-'+i+'.png')});
  await p.locator('canvas').focus();await p.keyboard.press('ArrowDown',{delay:150});await p.keyboard.press('Enter',{delay:150});
  await p.waitForFunction(()=>read('uzenet_network_mask')>=1 || read('mb_net_error')!==0,null,{timeout:90000});
  assert.equal((await state(p)).mb_net_error,0);
  await p.waitForTimeout(3000);
  console.log('LOBBY',i,await state(p));
  return p;
 }
 try{
  const a=await boot(0),b=await boot(1);
  for(const p of pages)await p.waitForFunction(()=>read('uzenet_network_mask')===3 && !read('uzenet_active'),null,{timeout:30000});
  for(let i=0;i<2;i++)await pages[i].screenshot({path:path.join(out,'browser-lobby-'+i+'.png')});
  await a.locator('canvas').focus();await a.keyboard.press('Enter',{delay:200});await a.waitForTimeout(2000);
  assert.equal((await state(a)).uzenet_active,0);assert.equal((await state(b)).uzenet_active,0);
  await a.screenshot({path:path.join(out,'browser-one-ready.png')});
  await b.locator('canvas').focus();await b.keyboard.press('Enter',{delay:200});
  for(const p of pages)await p.waitForFunction(()=>read('uzenet_active')===1 && read('playerslots')===0x50,null,{timeout:30000});
  await a.waitForTimeout(15000);
  for(let i=0;i<2;i++){
   assert.equal((await state(pages[i])).mb_net_error,0);
   await pages[i].screenshot({path:path.join(out,'browser-game-'+i+'.png')});
  }
  const before=await state(a);await a.waitForTimeout(2000);const after=await state(a);
  assert.notEqual(before.mb_net_frame,after.mb_net_frame);
  assert.deepEqual(errors,[]);
  fs.writeFileSync(path.join(out,'browser-result.json'),JSON.stringify({passed:true,states:await Promise.all(pages.map(state)),errors},null,2));
  console.log('PASS live CUzeboxEX: two humans, waiting names, one ready waits, both ready start with two CPUs, simulation advances without network fault');
 }catch(e){
  for(let i=0;i<pages.length;i++){console.log('FAIL_STATE',i,await state(pages[i]));console.log('UART',await pages[i].evaluate(()=>Array.from({length:42},(_,j)=>Module._web_read_sram(sym.mb_net+j))));await pages[i].screenshot({path:path.join(out,'browser-fail-'+i+'.png')});}
  throw e;
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
