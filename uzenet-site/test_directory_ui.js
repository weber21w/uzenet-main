const {chromium}=require('playwright');
const fs=require('fs'), path=require('path'), assert=require('assert');
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true});
 try{
  const page=await browser.newPage(); const errors=[];
  page.on('pageerror',e=>errors.push(e.message));
  let fail=false;
  const settings={enabled:false,server_id:'test-id',origin:'https://example.org',name:'Example',region:'Test'};
  const servers=[{origin:settings.origin,observation:'local',checked_at:1,
   manifest:{name:'Example & friends',region:'Test',services:{udp:{status:'unknown'}},capabilities:['directory-v1']}}];
  await page.route('http://test.local/**',async route=>{
   const request=route.request(),url=new URL(request.url());
   if(url.pathname==='/api/me')return route.fulfill({json:{csrf_token:'test-token'}});
   if(url.pathname==='/api/servers')return route.fulfill({status:fail?503:200,json:{servers}});
   if(url.pathname==='/api/admin/directory'){
    if(request.method()!=='GET')assert.equal(request.headers()['x-csrf-token'],'test-token');
    if(request.method()==='PUT')Object.assign(settings,request.postDataJSON());
    return route.fulfill({json:{settings,servers}});
   }
   const file=path.join(__dirname,url.pathname.slice(1));
   return route.fulfill({body:fs.readFileSync(file),contentType:file.endsWith('.html')?'text/html':file.endsWith('.js')?'text/javascript':'text/css'});
  });
  await page.goto('http://test.local/servers.html');
  await page.waitForSelector('#serverList h2');
  assert.equal(await page.locator('#serverList h2').textContent(),'Example & friends');
  assert((await page.locator('#serverList').textContent()).includes('UDP: unknown'));
  fail=true;await page.locator('#refreshDirectory').click();
  await page.waitForFunction(()=>document.querySelector('#serverList').children.length===0);
  await page.goto('http://test.local/admin/directory.html');
  await page.waitForSelector('#directoryAdmin:not(.hidden)');
  await page.locator('#publishServer').check();
  await page.locator('#directorySettings button').click();
  await page.waitForFunction(()=>document.querySelector('#directoryMessage').textContent.startsWith('Saved'));
  assert(settings.enabled);assert.deepEqual(errors,[]);
  console.log('PASS: public rendering, stale display removal, admin publication, CSRF headers');
 }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exit(1);});
