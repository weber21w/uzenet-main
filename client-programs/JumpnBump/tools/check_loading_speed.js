/* Compare the same ROM with its fast marker enabled/disabled; verify restore
 * after successful loading and after an SD bundle error. No public sign-ins. */
const {chromium}=require('playwright'),fs=require('fs'),path=require('path'),assert=require('assert');
const root=path.resolve(__dirname,'..'),out=path.join(root,'tests/build'),sym={};
for(const line of fs.readFileSync(path.join(out,'release-symbols.txt'),'utf8').split('\n')){
 const a=line.trim().split(/\s+/);if(a.length===3)sym[a[2]]=parseInt(a[0],16)&4095;
}
const original=fs.readFileSync(path.join(root,'default/JUMPNBMP.UZE'));
const fast=Buffer.from('04c0554358450100feff','hex'),normal=Buffer.from('04c0554358450000ffff','hex');
const size=original.readUInt32LE(8),program=original.subarray(512,512+size);
const start=program.indexOf(fast),end=program.indexOf(normal);
assert(start>=0 && end>start);assert.equal(program.indexOf(fast,start+1),-1);assert.equal(program.indexOf(normal,end+1),-1);
function crc32(buffer){let c=0xffffffff;for(const b of buffer){c^=b;for(let k=0;k<8;k++)c=(c>>>1)^((c&1)?0xedb88320:0);}return (c^0xffffffff)>>>0;}
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio','--disable-background-timer-throttling']});
 const results=[];
 try{
  for(const mode of ['control','hinted','load_error']){
   const p=await browser.newPage();await p.goto('https://uzenet.us/try/');await p.waitForFunction(()=>Module.ready);
   await p.evaluate(s=>{window.sym=s;window.read=n=>Module._web_read_sram(sym[n]);},sym);
   const buffer=Buffer.from(original);
   if(mode==='control'){buffer[512+start+2]^=1;buffer.writeUInt32LE(crc32(buffer.subarray(512,512+size)),334);}
   if(mode==='load_error')buffer[121*512]^=1;
   const before=Date.now();
   await p.locator('#rom').setInputFiles({name:'JUMPNBMP.UZE',mimeType:'application/octet-stream',buffer});
   if(mode==='load_error')await p.waitForFunction(()=>read('jnb_asset_error')===6,null,{timeout:45000});
   else await p.waitForFunction(()=>read('jnb_audio_loaded')===1 && read('jnb_un_stage')===5 && read('rcproam_vm_ready')===1,null,{timeout:45000});
   const load_ms=Date.now()-before;
   assert.equal(await p.evaluate(()=>typeof Module._main_web_frame_count),'function');
   const first=await p.evaluate(()=>Module._main_web_frame_count());
   await p.waitForTimeout(1200);
   const fields=(await p.evaluate(()=>Module._main_web_frame_count()))-first;
   assert(fields>=40 && fields<=100,`Normal pacing not restored (${mode}: ${fields} fields/1.2s)`);
   if(mode!=='load_error'){
    assert.equal(await p.evaluate(()=>read('render_lines_count')),168);
    await p.locator('canvas').focus();await p.keyboard.press('Enter',{delay:150});
    await p.waitForFunction(()=>read('jnb_un_stage')===3 && read('jnb_frame_counter')>5);
    const firstPlay=await p.evaluate(()=>Module._main_web_frame_count());await p.waitForTimeout(1200);
    const playFields=(await p.evaluate(()=>Module._main_web_frame_count()))-firstPlay;
    assert(playFields>=40 && playFields<=100,`Gameplay accelerated: ${playFields}`);
    results.push({mode,load_ms,normal_fields_1200ms:fields,play_fields_1200ms:playFields});
   }else results.push({mode,load_ms,normal_fields_1200ms:fields,error:6});
   console.log(results[results.length-1]);await p.close();
  }
  const acceleration_observed=results[1].load_ms<results[0].load_ms*.8;
  console.log({acceleration_observed});
  fs.writeFileSync(path.join(out,'loading-speed.json'),JSON.stringify({passed:true,acceleration_observed,rom_sha256:require('crypto').createHash('sha256').update(original).digest('hex'),fast_marker:start,normal_marker:end,results},null,2));
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
