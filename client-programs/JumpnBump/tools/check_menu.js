/* Exercise actual START/B/arrow input in the production browser AVR ROM. */
const {chromium}=require('playwright'),fs=require('fs'),path=require('path'),assert=require('assert');
const root=path.resolve(__dirname,'..'),out=path.join(root,'tests/build'),sym={};
for(const line of fs.readFileSync(path.join(out,'release-symbols.txt'),'utf8').split('\n')){
 const a=line.trim().split(/\s+/);if(a.length===3)sym[a[2]]=parseInt(a[0],16)&65535;
}
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio','--disable-background-timer-throttling']});
 try{
  const p=await browser.newPage();await p.goto('https://uzenet.us/try/');await p.waitForFunction(()=>Module.ready);
  const buffer=fs.readFileSync(path.join(root,'default/JUMPNBMP.UZE'));
  await p.locator('#rom').setInputFiles({name:'JUMPNBMP.UZE',mimeType:'application/octet-stream',buffer});
  await p.evaluate(s=>{window.sym=s;window.read=n=>Module._web_read_sram(sym[n]);},sym);
  await p.waitForFunction(()=>read('jnb_un_stage')===5,null,{timeout:45000});await p.locator('canvas').focus();
  await p.keyboard.press('Enter',{delay:100});await p.waitForFunction(()=>!(read('last_menu_pad')&8));await p.waitForFunction(()=>read('jnb_un_stage')===3 && read('jnb_frame_counter')>5);
  await p.keyboard.press('Enter',{delay:100});await p.waitForFunction(()=>read('jnb_ui_menu')===1 && read('jnb_ui_row')===0);
  const paused=await p.evaluate(()=>({frame:read('jnb_frame_counter'),player:Array.from({length:56},(_,i)=>Module._web_read_sram(sym.player+i))}));
  await p.keyboard.down('ArrowRight');await p.waitForTimeout(300);
  const still=await p.evaluate(()=>({frame:read('jnb_frame_counter'),player:Array.from({length:56},(_,i)=>Module._web_read_sram(sym.player+i))}));
  assert.deepEqual(still,paused,'Local menu changed simulation');await p.keyboard.up('ArrowRight');
  await p.keyboard.press('ArrowDown',{delay:100});await p.waitForFunction(()=>read('jnb_ui_menu')===2 && read('jnb_ui_row')===0);
  await p.locator('canvas').screenshot({path:path.join(out,'features72-menu.png')});
  await p.keyboard.press('ArrowUp',{delay:100});await p.waitForFunction(()=>read('jnb_ui_menu')===1);
  await p.keyboard.down('a');await p.waitForFunction(()=>read('jnb_ui_menu')===128);
  const held=await p.evaluate(()=>read('jnb_frame_counter'));await p.waitForTimeout(200);
  assert.equal(await p.evaluate(()=>read('jnb_frame_counter')),held,'Confirm leaked a held jump into resumed play');
  await p.keyboard.up('a');await p.waitForFunction(previous=>read('jnb_ui_menu')===0 && read('jnb_frame_counter')!==previous,held);
  await p.keyboard.press('Enter',{delay:100});await p.waitForFunction(()=>read('jnb_ui_menu')===1);
  await p.keyboard.press('ArrowDown',{delay:100});await p.waitForFunction(()=>read('jnb_ui_menu')===2);
  await p.keyboard.press('a',{delay:100});await p.waitForFunction(()=>read('jnb_un_stage')===5 && read('jnb_ui_menu')===0);
  assert.equal(await p.evaluate(()=>read('jnb_frame_counter')),0,'Quit did not reset the match');
  await p.keyboard.press('Enter',{delay:100});await p.waitForFunction(()=>read('jnb_un_stage')===3 && read('jnb_frame_counter')>5);
  const result={passed:true,rom_sha256:require('crypto').createHash('sha256').update(buffer).digest('hex'),local_paused:true,back_resumed:true,confirm_release_latch:true,quit_returned_to_title:true,new_local_match_started:true};
  fs.writeFileSync(path.join(out,'features72-menu-browser.json'),JSON.stringify(result,null,2));console.log('PASS START/BACK/QUIT, local pause, consumed confirm and fresh restart');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
