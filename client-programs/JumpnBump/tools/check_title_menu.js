/* Verify the original title art and visible choices, not just menu state. */
const {chromium}=require('playwright'),{PNG}=require('pngjs');
const fs=require('fs'),path=require('path'),assert=require('assert');
const root=path.resolve(__dirname,'..'),sym={};
for(const line of fs.readFileSync(path.join(root,'tests/build/release-symbols.txt'),'utf8').split('\n')){
 const a=line.trim().split(/\s+/);if(a.length===3)sym[a[2]]=parseInt(a[0],16)&65535;
}
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio']});
 try{
  const p=await browser.newPage();await p.goto('https://uzenet.us/try/');
  await p.waitForFunction(()=>Module.ready);
  const banks=Number(process.env.JNB_TEST_BANKS||2);
  const buffer=fs.readFileSync(path.join(root,'default/JUMPNBMP.UZE'));buffer[0x199]=banks;
  await p.locator('#rom').setInputFiles({name:'JUMPNBMP.UZE',mimeType:'application/octet-stream',buffer});
  await p.evaluate(s=>{window.sym=s;window.read=n=>Module._web_read_sram(sym[n]);},sym);
  await p.waitForFunction(()=>read('jnb_audio_loaded')===1 && read('jnb_un_stage')===5,null,{timeout:45000});
  assert.equal(await p.evaluate(()=>read('jnb_ram_banks')),banks);
  assert.equal(await p.evaluate(()=>read('jnb_music_available')),banks>=32?1:0);
  await p.locator('canvas').focus();await p.waitForTimeout(6000);
  for(const [stage,name] of [[5,'local'],[6,'uzenet']]){
   assert.equal(await p.evaluate(()=>read('jnb_un_stage')),stage);
   let visible=0;const frames=new Set();
   for(let i=0;i<6;i++){
    await p.waitForTimeout(107);
    const cursor=await p.evaluate(()=>{const b=sym.jnb_m18_sprites;return {y:Module._web_read_sram(b+2)|(Module._web_read_sram(b+3)<<8),width:Module._web_read_sram(b+4),pixels:Module._web_read_sram(b+8)|(Module._web_read_sram(b+9)<<8)};});
    assert.equal(cursor.y,stage===5?124:140);assert.equal(cursor.width,16);frames.add(cursor.pixels);
    const shot=await p.locator('canvas').screenshot(),png=PNG.sync.read(shot);
    let white=0,color=0,forest=0;
    for(let y=Math.floor(png.height*.33);y<Math.floor(png.height*.58);y++)for(let x=20;x<png.width-20;x++){
     const a=(y*png.width+x)*4;if(Math.max(...png.data.subarray(a,a+3))>20)forest++;
    }
    assert(forest<5,'Title background must be black below the original lettering');
    for(let y=Math.floor(png.height*.72);y<Math.floor(png.height*.93);y++)for(let x=0;x<png.width;x++){
     const a=(y*png.width+x)*4;if(png.data[a]>190 && png.data[a+1]>190 && png.data[a+2]>190)white++;
    }
    for(let a=0;a<png.data.length;a+=4)if(png.data[a+1]>png.data[a]+15)color++;
    if(white>20){
     if(!visible)fs.writeFileSync(path.join(root,`tests/build/title-menu-${name}.png`),shot);visible++;
    }
   }
   console.log(name,{visible,state:await p.evaluate(()=>({stage:read('jnb_un_stage'),cache:read('hud_net_cache'),map:Array.from({length:4},(_,i)=>Module._web_read_sram(sym.rcproam_vm+i))}))});
   assert(visible>=3,'Title choices/art missing');
   assert(frames.size>=2,'Walking bunny cursor did not animate');
   if(stage===5)await p.keyboard.press('ArrowDown',{delay:150});
  }
  // No browser connection: cancel an attempt, then recover from a failure.
  await p.keyboard.press('Enter',{delay:100});
  await p.waitForFunction(()=>read('jnb_un_stage')===0 || read('jnb_un_stage')===4);
  await p.keyboard.press('a',{delay:100});
  await p.waitForFunction(()=>read('jnb_un_stage')===5);
  await p.keyboard.press('ArrowDown',{delay:100});await p.keyboard.press('Enter',{delay:100});
  await p.waitForFunction(()=>read('jnb_un_stage')===4,null,{timeout:20000});
  await p.keyboard.press('a',{delay:100});
  await p.waitForFunction(()=>read('jnb_un_stage')===5);
  await p.keyboard.press('Enter',{delay:250});
  await p.waitForFunction(()=>read('jnb_un_stage')===3 && read('jnb_frame_counter')>10);
  fs.writeFileSync(path.join(root,`tests/build/title5-menu-${banks===2?'128':'4m'}.json`),JSON.stringify({passed:true,banks,rom_sha256:require('crypto').createHash('sha256').update(fs.readFileSync(path.join(root,'default/JUMPNBMP.UZE'))).digest('hex'),walking_cursor:true,cancel_connect:true,error_back_to_local:true},null,2));
  console.log(`PASS centered title, walking cursor, connection cancel/error recovery to local and ${banks*64} KiB audio mode`);
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
