const {chromium} = require('playwright');
const fs = require('fs');
const path = require('path');
const assert = require('assert');

(async () => {
  const browser = await chromium.launch({channel:'msedge', headless:true});
  try {
    const page = await browser.newPage({viewport:{width:1000,height:900}});
    const errors = []; page.on('pageerror', error => errors.push(error.message));
    let loggedIn = true;
    const slots = [1,2,3,4].map(slot => ({slot,label:`CUEX ${slot}`,status:'not_created',expires_at:null}));
    const mutations = [];
    await page.route('http://test.local/**', async route => {
      const req = route.request(), url = new URL(req.url());
      if(url.pathname.startsWith('/api/')){
        let value = {};
        if(url.pathname === '/api/me'){
          if(!loggedIn) return route.fulfill({status:401,json:{error:'Sign in required'}});
          value = {csrf_token:'test-csrf',display_name:'Developer',permissions:[],is_admin:false};
        } else if(url.pathname === '/api/account/development-certificates') value = {slots};
        else if(url.pathname.startsWith('/api/account/development-certificates/')){
          assert.equal(req.headers()['x-csrf-token'],'test-csrf');
          mutations.push(req.method() + ' ' + url.pathname);
          const suffix = url.pathname.split('/').slice(4);
          if(req.method() === 'POST'){
            for(const slot of slots) if(suffix[0] === 'download' || slot.slot === Number(suffix[0])) slot.status = 'ready';
            return route.fulfill({contentType:'application/octet-stream',body:Buffer.from('test-download')});
          }
          slots[Number(suffix[0])-1].status = 'revoked'; value = {ok:true};
        } else if(url.pathname === '/api/device-codes') value = {devices:[]};
        else if(url.pathname.endsWith('/enrollment-invites')) value = {invites:[]};
        else if(url.pathname.endsWith('/highscores')) value = {boards:[]};
        else if(url.pathname.endsWith('/elo')) value = {ratings:[]};
        return route.fulfill({json:value});
      }
      const file = path.join(__dirname,url.pathname.slice(1));
      return route.fulfill({body:fs.readFileSync(file),contentType:file.endsWith('.html')?'text/html':file.endsWith('.js')?'text/javascript':'text/css'});
    });
    await page.goto('http://test.local/account.html');
    await page.waitForSelector('#developmentCertificates .deviceRow');
    assert.equal(await page.locator('#developmentCertificates .deviceRow').count(),4);
    assert.equal(await page.locator('#developmentCertificates button:disabled').count(),4);
    const download = page.waitForEvent('download');
    await page.locator('#downloadDevelopmentCertificates').click();
    assert.equal((await download).suggestedFilename(),'CUEX-development.zip');
    await page.waitForFunction(() => !document.querySelector('#downloadDevelopmentCertificates').disabled);
    page.on('dialog', dialog => dialog.accept());
    await page.locator('#developmentCertificates .deviceRow').first().getByRole('button',{name:'Revoke'}).click();
    await page.waitForFunction(() => document.querySelector('#developmentCertificates').textContent.includes('revoked'));
    const single = page.waitForEvent('download');
    await page.locator('#developmentCertificates .deviceRow').first().getByRole('button',{name:'Download'}).click();
    assert.equal((await single).suggestedFilename(),'CUEX-1.zip');
    await page.waitForFunction(() => !document.querySelector('#downloadDevelopmentCertificates').disabled);
    assert.equal(mutations.length,3);
    await page.setViewportSize({width:390,height:844});
    assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth));
    loggedIn = false; await page.reload(); await page.waitForSelector('#signinCard:not(.hidden)');
    assert(!await page.locator('#downloadDevelopmentCertificates').isVisible());
    assert.deepEqual(errors,[]);
    console.log('PASS: account slot controls, ZIP downloads, revoke, mobile layout, signed-out visibility');
  } finally { await browser.close(); }
})().catch(error => { console.error(error); process.exitCode=1; });
