const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {spawn}=require('node:child_process');
const root=path.resolve(__dirname,'..');
const {chromium}=require(path.resolve(root,'../build/browser-test-deps/node_modules/playwright'));
(async()=>{
 const fixture=spawn('python3',[path.join(__dirname,'ui_fixture.py')],{stdio:['ignore','pipe','pipe']});
 let browser;
 try{
  const ready=await new Promise((resolve,reject)=>{let text='';fixture.stdout.on('data',data=>{text+=data;if(text.includes('\n'))resolve(JSON.parse(text.split('\n')[0]));});fixture.once('exit',code=>reject(Error('Fixture exited '+code)));});
  browser=await chromium.launch({headless:true});const page=await browser.newPage({viewport:{width:1000,height:1300}});
  await page.route('https://challenges.cloudflare.com/**',route=>route.fulfill({contentType:'text/javascript',body:'window.turnstile={render:(_e,o)=>{setTimeout(()=>o.callback("human"),0);return 1},reset:()=>{}};'}));
  const errors=[];page.on('pageerror',e=>errors.push(e.message));let posts=0;page.on('request',r=>{if(r.url().endsWith('/api/register'))posts++;});
  await page.goto(ready.url+'/register.html');await page.locator('#registerButton').waitFor({state:'visible'});
  await page.waitForFunction(()=>!document.getElementById('registerButton').disabled);
  assert.equal(await page.locator('#acceptTerms').isChecked(),false);
  assert.equal(await page.locator('#acceptTerms').getAttribute('required'),'');
  const policy=await(await page.request.get(ready.url+'/api/service-agreement')).json();
  assert.ok((await page.locator('#agreementText').textContent()).includes('open-source'));
  assert.equal(await page.locator('#agreementLink').getAttribute('href'),policy.url);
  await page.locator('#displayName').fill('AgreePlayer');await page.locator('#password').fill('fixture-password-only');await page.locator('#confirmPassword').fill('fixture-password-only');
  await page.locator('#registerButton').click();assert.equal(posts,0);
  await page.evaluate(()=>document.getElementById('registerForm').dispatchEvent(new Event('submit',{bubbles:true,cancelable:true})));
  await page.waitForFunction(()=>document.getElementById('registerMsg').textContent.includes('agree'));assert.equal(posts,0);
  fs.mkdirSync(path.join(__dirname,'proof'),{recursive:true});await page.screenshot({path:path.join(__dirname,'proof/registration.png'),fullPage:true});
  await page.locator('#acceptTerms').check();await page.locator('#registerButton').click();await page.waitForURL('**/account.html');
  const result=await(await page.request.get(ready.url+'/fixture/result')).json();
  assert.equal(posts,1);assert.equal(result.users,1);assert.equal(result.agreements.length,1);
  assert.equal(result.agreements[0].version,policy.version);assert.equal(result.agreements[0].terms_sha256,policy.sha256);assert.deepEqual(errors,[]);
  console.log('PASS: visible agreement, unchecked required checkbox, client guard, real API acceptance and atomic consent record');
 }finally{if(browser)await browser.close();fixture.kill('SIGTERM');}
})().catch(error=>{console.error(error);process.exitCode=1;});
