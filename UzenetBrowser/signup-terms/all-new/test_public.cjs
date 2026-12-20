/* Read-only live verification: never submit a valid invitation or signup. */
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto'),assert=require('node:assert/strict');
const {chromium}=require(path.resolve(__dirname,'../../../build/browser-test-deps/node_modules/playwright'));
(async()=>{
 const manifest=JSON.parse(fs.readFileSync(path.join(__dirname,'staged/manifest.json')));
 const browser=await chromium.launch({headless:true});
 try{
  const page=await browser.newPage({viewport:{width:1000,height:1300}});const errors=[];let submissions=0;
  page.on('pageerror',e=>errors.push(e.message));page.on('request',r=>{if(r.method()==='POST')submissions++;});
  await page.goto('https://uzenet.us/console-agreement.html');
  await page.waitForFunction(()=>!document.getElementById('acceptButton').disabled);
  assert.equal(await page.locator('#acceptTerms').isChecked(),false);
  assert.equal(await page.locator('#acceptTerms').getAttribute('required'),'');
  assert.ok((await page.locator('#agreementText').textContent()).includes('network activity'));
  const policy=await(await page.request.get('https://uzenet.us/api/service-agreement')).json();
  assert.equal(policy.version,manifest.version);assert.equal(policy.sha256,'1eea48156e59cd9edb682058c31e2ff3f2d7bc45ccc686e434160d30278ea3c4');
  const options=await(await page.request.get('https://uzenet.us/api/console-agreement')).json();
  assert.equal(typeof options.console_email_available,'boolean');
  for(const [name,item] of Object.entries(manifest.files)){
   if(!name.startsWith('site/'))continue;
   const response=await page.request.get('https://uzenet.us/'+name.slice(5),{headers:{'Cache-Control':'no-cache'}});
   assert.equal(response.status(),200);assert.equal(crypto.createHash('sha256').update(await response.body()).digest('hex'),item.after);
  }
  assert.equal(submissions,0);assert.deepEqual(errors,[]);
  fs.mkdirSync(path.join(__dirname,'proof'),{recursive:true});await page.screenshot({path:path.join(__dirname,'proof/public-console-agreement.png'),fullPage:true});
  fs.writeFileSync(path.join(__dirname,'proof/public.json'),JSON.stringify({passed:true,version:policy.version,terms_sha256:policy.sha256,unchecked:true,required:true,submissions,console_email_available:options.console_email_available,site_files_verified:5,pageErrors:errors},null,2)+'\n');
  console.log('PASS: live console agreement, unchanged policy digest, unchecked required checkbox, all five site hashes; no signup submitted');
 }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
