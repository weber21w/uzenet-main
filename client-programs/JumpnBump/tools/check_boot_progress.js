/* Real AVR/SD loader: one active line, white track and monotonic red prefix. */
const {chromium}=require('playwright'),fs=require('fs'),path=require('path'),assert=require('assert');
const {PNG}=require('pngjs');
const root=path.resolve(__dirname,'..'),out=path.join(root,'tests/build'),sym={};
for(const line of fs.readFileSync(path.join(out,'release-symbols.txt'),'utf8').split('\n')){
 const a=line.trim().split(/\s+/);if(a.length===3)sym[a[2]]=parseInt(a[0],16)&4095;
}
const rom=fs.readFileSync(path.join(root,'default/JUMPNBMP.UZE'));
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--mute-audio']});
 try{
  const p=await browser.newPage();await p.goto('https://uzenet.us/try/');
  await p.waitForFunction(()=>Module.ready);
  await p.evaluate(s=>{window.sym=s;window.read=n=>Module._web_read_sram(sym[n]);},sym);
  await p.locator('#rom').setInputFiles({name:'JUMPNBMP.UZE',mimeType:'application/octet-stream',buffer:rom});
  const samples=[];let saved=false,loaded=false;
  for(let i=0;i<2000;i++){
   const s=await p.evaluate(()=>{
    const loaded=read('jnb_audio_loaded'),mode=read('m18_loading_raster');
    if(loaded || mode!==2)return {loaded,mode,stage:read('jnb_un_stage')};
    const row=Array.from({length:240},(_,x)=>Module._web_read_sram(sym.jnb_audio_ring+x));
    let red=0;while(red<240 && row[red]===0x07)red++;
    return {loaded,mode,red,valid:row.slice(red).every(v=>v===255),lines:read('m18_loading_lines'),kernelLines:read('render_lines_count')};
   });
   if(s.loaded){loaded=true;break;}
   if(s.mode===2 && s.valid){
    assert.equal(s.lines,1);assert.equal(s.kernelLines,1);
    if(samples.length)assert(s.red>=samples[samples.length-1].red);
    samples.push(s);
    if(!saved && s.red>10 && s.red<220){
     const shot=await p.locator('canvas').screenshot();
     const png=PNG.sync.read(shot);let red=0,white=0;
     for(let j=0;j<png.data.length;j+=4){
      const [r,g,b]=png.data.subarray(j,j+3);
      if(r>200 && g<40 && b<40)red++;
      if(r>200 && g>200 && b>200)white++;
     }
     assert(red>5 && white>50,'Rendered progress must be red over white');
     fs.writeFileSync(path.join(out,'boot-progress.png'),shot);saved=true;
    }
   }
   await p.waitForTimeout(10);
  }
  assert(loaded,'Loader did not finish');assert(saved,'Partial progress line not observed');
  assert(new Set(samples.map(s=>s.red)).size>=3,'Progress did not advance');
  await p.waitForFunction(()=>read('jnb_un_stage')===5 && read('m18_loading_raster')===0);
  assert.equal(await p.evaluate(()=>read('render_lines_count')),168);
  fs.writeFileSync(path.join(out,'boot-progress.json'),JSON.stringify({passed:true,rom_sha256:require('crypto').createHash('sha256').update(rom).digest('hex'),samples},null,2));
  console.log('PASS one-line white/red boot progress, monotonic fill, normal raster restored; samples',samples.length);
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
