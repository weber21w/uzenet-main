// Run with Node and Playwright available in NODE_PATH.
const {firefox, chromium} = require('playwright');
const assert = require('assert');
const path = require('path');
(async () => {
  const browser = process.env.CHAT_TEST_EDGE ? await chromium.launch({headless:true, channel:'msedge'}) :
    await firefox.launch({headless:true, executablePath:process.env.CHAT_TEST_BROWSER ? path.resolve(process.env.CHAT_TEST_BROWSER) : undefined});
  try {
    const page = await browser.newPage();
    await page.setContent('<html><head></head><body><div id="screen"><canvas id="canvas" tabindex="0"></canvas></div></body></html>');
    await page.evaluate(() => {
      window.Module = {canvas:document.getElementById('canvas')};
      window.sockets = []; window.gameKeys = 0;
      window.addEventListener('keydown', () => gameKeys++);
      window.WebSocket = class {
        constructor(url) { this.url=url; this.readyState=1; this.bufferedAmount=0; this.sent=[]; sockets.push(this); }
        send(data) { this.sent.push(JSON.parse(data)); }
        close() {}
      };
    });
    await page.addScriptTag({path:path.resolve(__dirname, '../uzenet-site/try/chat.js')});
    assert(await page.locator('#chatText').isDisabled());
    await page.evaluate(() => { Module.browserChat.connect('test'); sockets[0].onopen(); sockets[0].onmessage({data:JSON.stringify({type:'chat_state',enabled:true})}); });
    await page.locator('#chatText').pressSequentially('Hello there');
    await page.locator('#chatText').press('Enter');
    assert.deepEqual(await page.evaluate(() => sockets[0].sent), [{token:'test'},{text:'Hello there'}]);
    assert.equal(await page.evaluate(() => gameKeys), 0);
    await page.evaluate(() => {
      for(let i=0;i<105;i++) sockets[0].onmessage({data:JSON.stringify({type:'chat_message',name:'<img src=x>',text:'<script>bad()</script>'})});
    });
    assert.equal(await page.locator('#chatLog p').count(), 100);
    assert.equal(await page.locator('#chatLog img, #chatLog script').count(), 0);
    await page.locator('#chatText').press('Escape');
    assert.equal(await page.evaluate(() => document.activeElement.id), 'canvas');
    await page.evaluate(() => { Module.browserChat.reset(); });
    assert(await page.locator('#chatText').isDisabled());
    assert.equal(await page.locator('#chatLog p').count(), 0);
    await page.evaluate(() => { Module.browserChat.connect('new'); sockets[0].onclose(); sockets[1].onmessage({data:JSON.stringify({type:'chat_state',enabled:true})}); });
    assert(await page.locator('#chatText').isEnabled());
    await page.setViewportSize({width:375,height:800});
    assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth));
    console.log('PASS: chat send, keyboard isolation, escaping, history bound, reset, reconnect, mobile layout');
  } finally { await browser.close(); }
})().catch(error => {console.error(error); process.exitCode=1;});
