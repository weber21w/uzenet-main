const fs=require('fs'),path=require('path'),assert=require('assert');
const {chromium}=require('C:/Users/lwebe/.cache/codex-runtimes/codex-primary-runtime/dependencies/node/node_modules/playwright');
const stage=path.resolve('default/releases/overworld-20261027'),sym=JSON.parse(fs.readFileSync(stage+'/symbols.json'));
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio']});
 try{
  const p=await browser.newPage();
  if(process.argv.includes('--staged'))await p.route('https://uzenet.us/try/',route=>route.fulfill({path:path.resolve('default/releases/manual-loader-20261027/index.html'),contentType:'text/html'}));
  await p.goto('https://uzenet.us/try/');await p.waitForFunction(()=>Module.ready);
  await p.locator('#rom').setInputFiles(stage+'/LINKAWAK.UZE');
  if(process.argv.includes('--verify'))await p.waitForFunction(s=>Module._web_read_sram(s.live_enabled)===1&&Module._web_read_sram(s.live_error)===0,sym,{timeout:60000});
  else await p.waitForTimeout(12000);
  const r=await p.evaluate(s=>({error:Module._web_read_sram(s.live_error),enabled:Module._web_read_sram(s.live_enabled),files:Module.FS.readdir('/user/roms/'),frames:Module._main_web_frame_count()}),sym);
  if(process.argv.includes('--verify')){
   assert.equal(r.error,0);assert.equal(r.enabled,1);assert(r.files.includes('WORLD.DAT')&&r.files.includes('NAV.DAT'));
   await p.locator('canvas').focus();await p.keyboard.press('Enter',{delay:150});
   await p.waitForFunction(s=>Module._web_read_sram(s.screen)===1,sym);
   r.title_input_verified=true;r.passed=true;
  }
  const label=process.argv.includes('--staged')?'staged':'live';
  await p.locator('canvas').screenshot({path:`default/releases/manual-loader-20261027/manual-${label}.png`});
  fs.writeFileSync(`default/releases/manual-loader-20261027/manual-${label}.json`,JSON.stringify(r,null,2));console.log(r);
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
