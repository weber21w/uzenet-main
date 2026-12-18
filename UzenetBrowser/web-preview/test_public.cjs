/* Read-only post-deployment verification. Uses a new anonymous browser context.
 * Run only after root activates the preview and publishes the current ROM. */
'use strict';
const assert = require('node:assert/strict');
const crypto = require('node:crypto');
const fs = require('node:fs');
const path = require('node:path');
const root = path.resolve(process.env.UZE_BROWSER_PROJECT || path.join(__dirname, '..'));
const {chromium} = require(process.env.UZE_PLAYWRIGHT_MODULE || path.join(root, '../build/browser-test-deps/node_modules/playwright'));
const release = JSON.parse(fs.readFileSync(path.join(root, 'official-rom.json'), 'utf8'));
const manifest = JSON.parse(fs.readFileSync(path.join(root, 'web-preview/frontend/manifest.json'), 'utf8'));
const rom = fs.readFileSync(path.join(root, 'default/UZEBROWS.uze'));
const digest = bytes => crypto.createHash('sha256').update(bytes).digest('hex');
const romSha = digest(rom);
const base = new URL('https://uzenet.us/try/browser/');
const output = path.join(root, 'web-preview/proof');
const allowed = ['index.html','app.js','uzenet.js','cuzebox.js','cuzebox.wasm','build.json','source.tar.gz','frontend-source.tar.gz'];

(async () => {
  assert.equal(rom.length, 67072, 'The complete padded cartridge and appended payload are required');
  assert.equal(release.room_rom_id, 'UZWEB001');
  assert.ok(Number.isSafeInteger(release.build) && release.build > 0);
  assert.equal(manifest.protocol, 'uzeweb-v1');
  assert.deepEqual(Object.keys(manifest.public_files).sort(), allowed.sort());
  fs.mkdirSync(output, {recursive:true});
  const browser = await chromium.launch({headless:true,args:['--mute-audio','--disable-background-timer-throttling','--disable-renderer-backgrounding']});
  const context = await browser.newContext({viewport:{width:1200,height:1100}});
  const page = await context.newPage();
  const errors = [];
  const sockets = [];
  const result = {url:base.href,verifiedAt:new Date().toISOString(),release:{room_rom_id:release.room_rom_id,build:release.build,version:release.version},assets:{}};
  page.on('pageerror', error => errors.push(error.message));
  page.on('websocket', socket => sockets.push(socket.url()));
  try {
    const navigation = await page.goto(base.href, {waitUntil:'domcontentloaded',timeout:45000});
    assert.equal(navigation.status(), 200, 'Public preview page is unavailable');
    await page.waitForFunction(() => typeof Module !== 'undefined' && Module.ready && Module.browserLoaded, null, {timeout:120000});
    const loaded = await page.evaluate(async () => {
      const bytes = Module.FS.readFile('/user/roms/UZEBROWS.UZE');
      const sha = Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256', bytes)), value => value.toString(16).padStart(2,'0')).join('');
      const metadata = Module.browserRom;
      return {bytes:bytes.length,sha,isolated:Module.browserStorageIsolated,ready:Module.ready,loaded:Module.browserLoaded,
        metadata:{id:metadata.id,room_rom_id:metadata.room_rom_id,build:metadata.build,version:metadata.version,file_size:metadata.file_size,sha256:metadata.sha256},
        frameExport:typeof Module._main_web_frame_count,frames:Module._main_web_frame_count?.(),
        source:document.getElementById('browserSource').getAttribute('href')};
    });
    assert.equal(loaded.bytes, rom.length);
    assert.equal(loaded.sha, romSha);
    assert.equal(loaded.isolated, true, 'Preview storage must be isolated from other emulator pages');
    assert.equal(loaded.metadata.sha256, romSha);
    assert.equal(loaded.metadata.file_size, rom.length);
    assert.equal(loaded.metadata.room_rom_id, release.room_rom_id);
    assert.equal(loaded.metadata.build, release.build);
    assert.equal(loaded.metadata.version, release.version);
    assert.ok(Number.isSafeInteger(loaded.metadata.id) && loaded.metadata.id > 0);
    assert.equal(loaded.source, '/downloads/uzenet-browser-build' + release.build + '/source.tar.gz');
    assert.equal(loaded.frameExport, 'function', 'Actual WASM frame counter export is missing');
    await page.waitForFunction(before => Module._main_web_frame_count() > before + 2, loaded.frames, {timeout:15000});
    result.rom = {bytes:loaded.bytes,sha256:loaded.sha,catalogId:loaded.metadata.id};
    result.runtime = {ready:loaded.ready,loaded:loaded.loaded,isolatedStorage:loaded.isolated,
      framesBefore:loaded.frames,framesAfter:await page.evaluate(() => Module._main_web_frame_count())};
    for (const [name, expected] of Object.entries(manifest.public_files)) {
      assert.match(expected, /^[0-9a-f]{64}$/);
      const response = await page.request.get(new URL(name,base).href, {timeout:60000,headers:{'Cache-Control':'no-cache'}});
      assert.equal(response.status(), 200, 'Public asset unavailable: ' + name);
      const bytes = await response.body();
      const actual = digest(bytes);
      assert.equal(actual, expected, 'Public asset differs from reviewed manifest: ' + name);
      result.assets[name] = {bytes:bytes.length,sha256:actual};
      await response.dispose();
    }
    assert.equal(sockets.length, 0, 'Loading the anonymous preview must not open a websocket');
    await page.locator('#online').click();
    await page.waitForFunction(() => document.getElementById('networkStatus').textContent.startsWith('Sign in'), null, {timeout:15000});
    assert.equal(sockets.length, 0, 'Anonymous Connect must stop before opening a websocket');
    result.anonymousConnect = {websockets:0,message:await page.locator('#networkStatus').textContent()};
    assert.equal(await page.locator('#guestOnline').isEnabled(), true);
    assert.equal(await page.locator('input[type="checkbox"]').count(), 0, 'No separate browser agreement is required');
    const guest = await page.evaluate(() => new Promise(resolve => {
      const url = new URL('/browser/ws', location.href);url.protocol = 'wss:';
      const socket = new WebSocket(url.href);
      let settled = false;
      const finish = value => {
        if (settled) return;
        settled = true;clearTimeout(timer);resolve(value);
      };
      const timer = setTimeout(() => {socket.close();finish({code:0,reason:'Guest handshake timed out',clean:false});},15000);
      socket.onopen = () => socket.send(JSON.stringify({protocol:'uzeweb-v1',guest:true}));
      socket.onmessage = event => {
        if (typeof event.data === 'string') {const result=JSON.parse(event.data);socket.close();finish(result);}
      };
      socket.onclose = event => finish({code:event.code,reason:event.reason,clean:event.wasClean});
      // The close event carries the useful result for TLS/network errors too.
      socket.onerror = () => {};
    }));
    assert.equal(guest.status, 'connected', 'The deployed route must allow guest browser sessions');
    assert.equal(guest.protocol, 'uzeweb-v1');assert.match(guest.player, /^Guest/);
    assert.equal(sockets.length, 1, 'Only the explicit anonymous guest probe may open a websocket');
    result.guestHandshake = {status:guest.status,protocol:guest.protocol,temporaryIdentity:true};
    await page.screenshot({path:path.join(output,'public-browser.png')});
    assert.deepEqual(errors, [], 'The public page emitted uncaught errors');
    result.pageErrors = errors;
    result.status = 'passed';
    fs.writeFileSync(path.join(output,'public-result.json'),JSON.stringify(result,null,2)+'\n');
    console.log('PASS: public WASM/AVR cartridge, complete ROM checksum, eight pinned assets, isolated storage, account sign-in gate and explicit live guest access');
  } catch (error) {
    result.status = 'failed';result.error = error.message;result.pageErrors = errors;
    fs.writeFileSync(path.join(output,'public-result.json'),JSON.stringify(result,null,2)+'\n');
    await page.screenshot({path:path.join(output,'public-browser.png')}).catch(() => {});
    throw error;
  } finally {
    await browser.close();
  }
})().catch(error => {console.error(error.message);process.exitCode = 1;});
