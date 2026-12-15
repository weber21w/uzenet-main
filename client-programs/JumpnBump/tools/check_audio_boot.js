const {chromium}=require('playwright'),fs=require('fs'),path=require('path');
const root=path.resolve(__dirname,'..'),symbols={};
for(const line of fs.readFileSync(path.join(root,'tests/build/release-symbols.txt'),'utf8').split('\n')){
 const a=line.trim().split(/\s+/);if(a.length===3)symbols[a[2]]=parseInt(a[0],16)&65535;
}
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio']});
 const p=await browser.newPage();
 await p.goto('https://uzenet.us/try/');await p.waitForFunction(()=>Module.ready);
 await p.locator('#rom').setInputFiles(path.join(root,'default/JUMPNBMP.UZE'));
 await p.waitForTimeout(15000);
 console.log(await p.evaluate(s=>{
  const get=n=>Module._web_read_sram(s[n]);
  return {stage:get('jnb_un_stage'),banks:get('jnb_ram_banks'),error:get('jnb_asset_error'),loaded:get('jnb_audio_loaded'),
   sector:Module._web_read_sram(s.jnb_audio_ring)|(Module._web_read_sram(s.jnb_audio_ring+1)<<8),
   sd_response:Module._web_read_sram(s.jnb_audio_ring+2),sd_token:Module._web_read_sram(s.jnb_audio_ring+3),
   exports:Object.keys(Module).filter(k=>/web.*(sd|spi|sram|audio)/.test(k)),
   fs:Array.from({length:32},(_,i)=>Module._web_read_sram(s.rcproam_vm_ram_tiles+512+i))};
 },symbols));
 await p.screenshot({path:path.join(root,'tests/build/audio-boot.png')});await browser.close();
})().catch(e=>{console.error(e);process.exitCode=1;});
