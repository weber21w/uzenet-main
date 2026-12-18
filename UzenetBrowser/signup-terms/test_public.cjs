/* Read-only live notice/checkbox verification; no signup or email submission. */
const fs=require('node:fs'),path=require('node:path'),crypto=require('node:crypto'),assert=require('node:assert/strict');
const {chromium}=require(path.resolve(__dirname,'../../build/browser-test-deps/node_modules/playwright'));
(async()=>{
 const manifest=JSON.parse(fs.readFileSync(path.join(__dirname,'staged/manifest.json')));
 const browser=await chromium.launch({headless:true});
 try{
  const page=await browser.newPage({viewport:{width:1000,height:1300}});
  await page.route('https://challenges.cloudflare.com/**',route=>route.fulfill({contentType:'text/javascript',body:'window.turnstile={render:()=>1,reset:()=>{}};'}));
  const errors=[];page.on('pageerror',e=>errors.push(e.message));let submissions=0;
  page.on('request',r=>{if(r.method()==='POST'&&/\/api\/(register|signup-email)$/.test(new URL(r.url()).pathname))submissions++;});
  // A dummy fragment selects the final form; fragments are not sent to the
  // server, and this check never submits or claims a verified email address.
  await page.goto('https://uzenet.us/register.html#verify='+'a'.repeat(43));
  await page.waitForFunction(()=>document.getElementById('agreementText').textContent.includes('open-source'));
  await page.locator('#acceptTerms').waitFor({state:'visible'});
  assert.equal(await page.locator('#acceptTerms').isChecked(),false);
  assert.equal(await page.locator('#acceptTerms').getAttribute('required'),'');
  const policy=await(await page.request.get('https://uzenet.us/api/service-agreement')).json();
  assert.equal(policy.version,manifest.version);assert.equal(policy.sha256,manifest.terms_sha256);
  assert.equal(await page.locator('#agreementLink').getAttribute('href'),policy.url);
  for(const [name,item] of Object.entries(manifest.files)){
   if(!name.startsWith('site/'))continue;
   const response=await page.request.get('https://uzenet.us/'+name.slice(5),{headers:{'Cache-Control':'no-cache'}});
   assert.equal(response.status(),200);assert.equal(crypto.createHash('sha256').update(await response.body()).digest('hex'),item.after);
  }
  assert.equal(submissions,0);assert.deepEqual(errors,[]);
  fs.mkdirSync(path.join(__dirname,'proof'),{recursive:true});
  await page.screenshot({path:path.join(__dirname,'proof/public-registration.png'),fullPage:true});
  fs.writeFileSync(path.join(__dirname,'proof/public.json'),JSON.stringify({passed:true,version:policy.version,terms_sha256:policy.sha256,unchecked:true,required:true,registration_submissions:submissions,site_files_verified:4,pageErrors:errors},null,2)+'\n');
  console.log('PASS: live agreement copy and hashes, visible unchecked required signup checkbox; no signup or email sent');
 }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
