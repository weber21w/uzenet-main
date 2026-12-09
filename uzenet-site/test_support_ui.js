const {chromium}=require(process.env.PLAYWRIGHT_MODULE||'playwright');
const fs=require('fs'),path=require('path'),assert=require('assert');
(async()=>{
 const browser=await chromium.launch({executablePath:process.env.PLAYWRIGHT_BROWSER,headless:true});
 try{
  const page=await browser.newPage({viewport:{width:1280,height:900}}),errors=[];
  page.on('pageerror',e=>errors.push(e.message));
  let allowed=true;
  const s={code:'A123B456',user_id:7,state:'waiting',claimed_by:null,created_at:1700000000,expires_at:1900000000,last_seen:1700000010,event_count:1,tool_build:2026120402,firmware_build:0x1c2b813c};
  const events=[{seq:1,tick:65535,kind:2,stage:7,result:2,value:0}];
  await page.route('http://test.local/**',async route=>{
   const req=route.request(),url=new URL(req.url());
   if(url.pathname==='/api/me')return route.fulfill({json:{id:1,csrf_token:'test-csrf'}});
   if(url.pathname.startsWith('/api/admin/support')){
    if(!allowed)return route.fulfill({status:403,json:{error:'Administrator access required.'}});
    if(url.pathname==='/api/admin/support')return route.fulfill({json:{sessions:[s],read_only:true}});
    if(req.method()==='POST'){
     assert.equal(req.headers()['x-csrf-token'],'test-csrf');const body=req.postDataJSON();
     assert.deepEqual(Object.keys(body),['action']);
     if(body.action==='claim'){s.claimed_by=1;s.state='claimed';}
     else{assert.equal(body.action,'close');s.state='closed';}
    }
    return route.fulfill({json:{session:s,events:events.filter(e=>e.seq>Number(url.searchParams.get('after')||0)),read_only:true}});
   }
   const file=path.join(__dirname,url.pathname.slice(1));
   return route.fulfill({body:fs.readFileSync(file),contentType:file.endsWith('.html')?'text/html':file.endsWith('.js')?'text/javascript':'text/css'});
  });
  await page.goto('http://test.local/admin/support.html');
  await page.getByRole('button',{name:/A123B456/}).click();
  await page.locator('#trace').filter({hasText:'AT CIPSTART TIMEOUT'}).waitFor();
  await page.getByRole('button',{name:'Claim session',exact:true}).click();
  await page.waitForFunction(()=>document.getElementById('state').textContent.includes('Admin #1'));
  assert(await page.locator('#claim').isDisabled());
  events.push({seq:2,tick:3,kind:5,stage:0,result:0,value:4},
   {seq:3,tick:4,kind:1,stage:4,result:3,value:0x0102},
   {seq:4,tick:5,kind:1,stage:5,result:0,value:24},
   {seq:5,tick:6,kind:1,stage:6,result:2,value:0},
   {seq:6,tick:7,kind:1,stage:7,result:0,value:192},
   {seq:7,tick:8,kind:1,stage:8,result:0,value:258},
   {seq:8,tick:9,kind:1,stage:9,result:3,value:0},
   {seq:9,tick:10,kind:1,stage:10,result:1,value:0},
   {seq:10,tick:11,kind:1,stage:11,result:1,value:0},
   {seq:11,tick:12,kind:1,stage:12,result:0,value:0});
  await page.getByRole('button',{name:'Refresh',exact:true}).click();
  await page.locator('#trace').filter({hasText:'TLS round trip 4 ticks (~67 ms)'}).waitFor();
  assert.equal((await page.locator('#trace').textContent()).split('\n').length,11);
  assert((await page.locator('#trace').textContent()).includes('WiFi step=3 result=1 join=2'));
  assert((await page.locator('#trace').textContent()).includes('WiFi received bytes=24'));
  assert((await page.locator('#trace').textContent()).includes('ESP mode=TUNNEL'));
  for(const expected of ['IPv4 octets 1-2: 192.0','IPv4 octets 3-4: 2.1','Detected flash: 4M','DNS resolution verified','TCP connection verified','Saved SSL repair result=0'])assert((await page.locator('#trace').textContent()).includes(expected));
  if(process.env.SUPPORT_SCREENSHOT)await page.screenshot({path:process.env.SUPPORT_SCREENSHOT,fullPage:true});
  s.state='disconnected';s.resumable=1;
  await page.getByRole('button',{name:'Refresh',exact:true}).click();
  await page.waitForFunction(()=>document.getElementById('state').textContent.startsWith('disconnected'));
  assert(!(await page.locator('#close').isDisabled()));
  await page.getByRole('button',{name:'End session',exact:true}).click();
  await page.waitForFunction(()=>document.getElementById('state').textContent.startsWith('closed'));
  assert(await page.locator('#close').isDisabled());
  allowed=false;await page.getByRole('button',{name:'Refresh',exact:true}).click();
  await page.waitForFunction(()=>document.getElementById('status').textContent.includes('Administrator access required'));
  assert(await page.locator('#detail').isHidden());assert.equal(await page.locator('#trace').textContent(),'');
  assert.equal(await page.locator('#sessions').textContent(),'');assert.deepEqual(errors,[]);
  console.log('PASS: support UI, authenticated claim/close, incremental live traces, firmware ID, no duplicate records and lost-access clearing');
 }finally{await browser.close();}
})().catch(e=>{console.error(e);process.exit(1);});
