const path=require('node:path'),assert=require('node:assert/strict'),fs=require('node:fs');
const {spawn}=require('node:child_process');
const {chromium}=require(path.resolve(__dirname,'../../../build/browser-test-deps/node_modules/playwright'));
(async()=>{
 const fixture=spawn('python3',[path.join(__dirname,'ui_fixture.py')],{stdio:['ignore','pipe','pipe']});let browser;
 try{
  const ready=await new Promise((resolve,reject)=>{let raw='';fixture.stdout.on('data',data=>{raw+=data;if(raw.includes('\n'))resolve(JSON.parse(raw.split('\n')[0]));});fixture.once('exit',code=>reject(Error('Fixture stopped '+code)));});
  browser=await chromium.launch({headless:true});const page=await browser.newPage({viewport:{width:1000,height:1300}});let approvals=0;
  page.on('request',r=>{if(r.method()==='POST'&&r.url().endsWith('/api/console-agreement'))approvals++;});
  await page.goto(ready.url+'/console-agreement.html');await page.waitForFunction(()=>!document.getElementById('acceptButton').disabled);
  assert.equal(await page.locator('#acceptTerms').isChecked(),false);await page.locator('#invitationCode').fill(ready.invitation);
  await page.locator('#acceptButton').click();assert.equal(approvals,0);
  await page.locator('#acceptTerms').check();await page.locator('#acceptButton').click();await page.waitForFunction(()=>document.getElementById('agreementMsg').textContent.includes('Agreement saved'));
  let state=await(await page.request.get(ready.url+'/fixture/result')).json();assert.equal(state.users,0);assert.equal(state.pending,1);assert.equal(approvals,1);
  await page.request.post(ready.url+'/fixture/redeem');state=await(await page.request.get(ready.url+'/fixture/result')).json();assert.equal(state.users,1);assert.equal(state.pending,0);assert.equal(state.agreements.length,1);assert.equal(state.agreements[0].source,'console-invitation');
  fs.mkdirSync(path.join(__dirname,'proof'),{recursive:true});await page.screenshot({path:path.join(__dirname,'proof/console-agreement.png'),fullPage:true});
  console.log('PASS: recipient sees agreement, unchecked checkbox blocks approval, no account before console redemption, receipt saved with new account');
 }finally{if(browser)await browser.close();fixture.kill('SIGTERM');}
})().catch(error=>{console.error(error);process.exitCode=1;});
