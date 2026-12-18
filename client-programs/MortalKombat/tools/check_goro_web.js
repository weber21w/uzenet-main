// Run the shipped browser WASM locally, using its debug pause/read hooks.
const fs=require('fs'),path=require('path'),http=require('http'),assert=require('assert/strict');
const {chromium}=require('playwright');
const root=path.resolve(__dirname,'..'),out=path.join(root,'build/actors'),site=path.resolve('C:/uzenet-master/uzenet-site');
const sym={};for(const line of fs.readFileSync(path.join(out,'MK.sym'),'utf8').split('\n')){const p=line.trim().split(/\s+/);if(p.length>=3)sym[p.at(-1)]=parseInt(p[0],16)&4095;}
const report={passed:false,rom_sha256:require('crypto').createHash('sha256').update(fs.readFileSync(path.join(out,'MORTALK1.UZE'))).digest('hex'),cases:[],errors:[]};
(async()=>{
 const server=http.createServer((req,res)=>{
  if(req.url.startsWith('/api/')){res.setHeader('Content-Type','application/json');res.end(req.url==='/api/roms'?'[]':'{}');return;}
  let name=path.resolve(site,'.'+req.url.split('?')[0]);if(name.endsWith(path.sep+'try')||name.endsWith(path.sep+'try'+path.sep))name=path.join(name,'index.html');
  if(!name.startsWith(site+path.sep)){res.writeHead(403).end();return;}
  fs.readFile(name,(e,b)=>{res.writeHead(e?404:200,{'Content-Type':({'.js':'text/javascript','.wasm':'application/wasm','.html':'text/html'})[path.extname(name)]||'application/octet-stream'});res.end(e?'Missing':b);});
 });
 await new Promise(r=>server.listen(0,'127.0.0.1',r));
 const browser=await chromium.launch({channel:'msedge',headless:true,args:['--disable-background-timer-throttling','--disable-renderer-backgrounding','--mute-audio']});
 const page=await browser.newPage({viewport:{width:1000,height:800}});page.on('pageerror',e=>report.errors.push(String(e)));
 try{
  await page.goto(`http://127.0.0.1:${server.address().port}/try/`);await page.waitForFunction(()=>Module.ready);
  console.log('WASM ready');
  await page.evaluate(s=>{window.sym=s;window.read=(n,k=1)=>Array.from({length:k},(_,i)=>Module._web_read_sram((s[n]+i)&4095));},sym);
  await page.locator('#rom').setInputFiles(path.join(out,'MORTALK1.UZE'));
  await page.waitForFunction(()=>read('mk_front_state')[0]===1&&read('walk_ready')[0]===1&&read('walk_error')[0]===0,null,{timeout:120000});
  console.log('Title loaded');
  await page.evaluate(()=>{
   Module._mainui_debug_set_paused(1);
   const bytes=Uint8Array.from({length:4096},(_,i)=>Module._web_read_sram(i));const heap=HEAPU8;
   if(!heap)throw Error('Browser debug heap unavailable');
   // Locate the exact SRAM backing array, then verify every write through the
   // exported read hook. This changes test setup, not the shipped WASM binary.
   let found=-1,anchor=256,score=-1;
   for(let i=256;i<3500;i++){const value=new Set(bytes.slice(i,i+16)).size;if(value>score&&bytes[i]){anchor=i;score=value;}}
   for(let hit=heap.indexOf(bytes[anchor]);hit>=0;hit=heap.indexOf(bytes[anchor],hit+1)){
    const a=hit-anchor;if(a<0||a+4096>heap.length)continue;
    let j=1;while(j<16&&heap[a+anchor+j]===bytes[anchor+j])j++;if(j!==16)continue;
    let i=256;while(i<4096&&heap[a+i]===bytes[i])i++;
    if(i===4096){if(found>=0)throw Error('Ambiguous SRAM backing');found=a;}
   }
   if(found<0)throw Error('SRAM backing not found');window.sramBase=found;
   window.put=(n,v)=>{for(let i=0;i<v.length;i++){const a=(sym[n]+i)&4095;HEAPU8[sramBase+a]=v[i];if(Module._web_read_sram(a)!==v[i])throw Error('SRAM write mismatch');}};
   put('mk_unlocked',[1]);put('mk_fighter',[2,7]);put('mk_game_mode',[1]);put('mk_select_ready',[3]);put('mk_front_state',[4]);Module._mainui_debug_set_paused(0);
  });
  console.log('Goro match selected');
  await page.waitForFunction(()=>read('mk_roster',2)[1]===7&&read('walk_ready')[0]===1&&read('mk_round_state')[0]===0,null,{timeout:180000});
  console.log('Goro match ready');
  for(const reverse of [false,true])for(const tick of [0,8,16,24,32,38]){
   await page.evaluate(({reverse,tick})=>{
    Module._mainui_debug_set_paused(1);
    for(const n of ['mk_action','mk_action_tick','mk_hit_latched','mk_stance','mk_jump_height','mk_launch_height','launch_velocity','mk_stun','mk_projectile','mk_guard_stun','mk_skill_step','mk_skill_tick','mk_movement_step','mk_movement_tick','mk_movement_done'])put(n,[0,0]);
    put('mk_damage',[0,0,0,0]);put('mk_round_state',[0]);put('mk_timer',[99]);put('mk_x',reverse?[80,40]:[32,72]);put('mk_camera',[48]);put('attack_facing',[+reverse,+!reverse]);put('mk_action',[0,13]);put('mk_action_tick',[0,tick]);put('oldmotion',[255,255]);Module._mainui_debug_set_paused(0);
   },{reverse,tick});
   await page.locator('canvas').focus();await page.keyboard.down('ArrowUp');await page.keyboard.down(reverse?'ArrowLeft':'ArrowRight');await page.keyboard.down('s');
   await page.waitForTimeout(220);await page.keyboard.up('ArrowUp');await page.keyboard.up(reverse?'ArrowLeft':'ArrowRight');await page.keyboard.up('s');await page.waitForTimeout(1500);
   const state=await page.evaluate(()=>({error:read('walk_error')[0],missed:read('walk_missed')[0],roster:read('mk_roster',2),actions:read('mk_action',2),frames:Module._main_web_frame_count()}));
   assert.equal(state.error,0);assert.equal(state.missed,0);assert.deepEqual(state.roster,[2,7]);report.cases.push({reverse,tick,...state});console.log(report.cases.at(-1));
  }
  assert.equal(report.errors.length,0);report.passed=true;
 }finally{
  console.log('Final browser state',await page.evaluate(()=>({front:read('mk_front_state'),ready:read('walk_ready'),error:read('walk_error'),roster:read('mk_roster',2),round:read('mk_round_state'),paused:Module._mainui_debug_is_paused(),frames:Module._main_web_frame_count()})).catch(String));
  await page.screenshot({path:path.join(out,'goro-web.png')});fs.writeFileSync(path.join(out,'goro-web-checks.json'),JSON.stringify(report,null,2));await browser.close();server.close();
 }
})().catch(e=>{console.error(e);process.exitCode=1;});
