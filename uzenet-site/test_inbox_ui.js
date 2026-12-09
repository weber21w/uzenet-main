const {chromium}=require('playwright');
const fs=require('fs'),path=require('path'),assert=require('assert');
(async()=>{
 const browser=await chromium.launch({channel:'msedge',headless:true});
 try{
  const page=await browser.newPage();const errors=[];page.on('pageerror',e=>errors.push(e.message));
  const item={id:1,title:'Peer <notice>',body:'Example server needs review.',kind:'trust_request',state:'open',created_at:1,read_at:null};
  let allowed=true;
  await page.route('http://test.local/**',async route=>{
   const req=route.request(),url=new URL(req.url());
   if(url.pathname==='/api/me')return route.fulfill({json:{csrf_token:'test'}});
   if(url.pathname.startsWith('/api/admin/messages')){
    if(!allowed)return route.fulfill({status:403,json:{error:'Administrator access required'}});
    if(req.method()==='POST'){
     assert.equal(req.headers()['x-csrf-token'],'test');
     const action=req.postDataJSON().action;item.read_at=1;
     if(action==='dismiss')item.state='dismissed';
    }
    return route.fulfill({json:{messages:[item],unread:item.read_at?0:1,trust_actions_available:false}});
   }
   const file=path.join(__dirname,url.pathname.slice(1));
   return route.fulfill({body:fs.readFileSync(file),contentType:file.endsWith('.html')?'text/html':file.endsWith('.js')?'text/javascript':'text/css'});
  });
  await page.goto('http://test.local/admin/messages.html');
  await page.getByRole('button',{name:'Mark read',exact:true}).waitFor();
  assert.equal(await page.locator('#messages h2').textContent(),'Peer <notice>');
  assert((await page.locator('#messages').textContent()).includes('Trust decision unavailable'));
  await page.getByRole('button',{name:'Mark read',exact:true}).click();
  await page.waitForFunction(()=>document.getElementById('messageStatus').textContent.startsWith('0 unread'));
  await page.getByRole('button',{name:'Dismiss for all admins',exact:true}).click();
  await page.waitForFunction(()=>document.getElementById('messages').textContent.includes('dismissed'));
  allowed=false;await page.getByRole('button',{name:'Refresh',exact:true}).click();
  await page.waitForFunction(()=>document.getElementById('messages').children.length===0);
  assert.deepEqual(errors,[]);console.log('PASS: inbox rendering, trust limitation, read/dismiss, and lost-access clearing');
 }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exit(1);});
