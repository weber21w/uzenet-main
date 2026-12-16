#!/usr/bin/env node
// Browser against native emulator, end to end, and how fast the match runs.
//
// Runs uzenet-relay, the WebSocket gateway and the /emu_lobby page on
// loopback, a headless native CUzeboxEX that hosts a lobby match, and a
// headless Chrome that opens the lobby page, joins the match with the
// browser build of CUzeboxEX and plays it. Netplay runs in lockstep, so the
// native emulator only advances as fast as the browser keeps up: the test
// reports frames per second on both sides and fails below --min-fps.
//
// Needs Node 22 or later (built-in WebSocket and fetch) and nothing from npm:
// Chrome is driven over its DevTools protocol.
//
//   node uzenet-relay/tests/test_browser_match.js \
//     --chrome /path/to/chrome-headless-shell \
//     --build  /path/to/cuzebox-ex/_obj_/emscripten   (make TSYS=emscripten FLAG_WEB_NETPLAY=1 VER_NAME=X)
//     --native /path/to/cuzebox                       (make VER_NAME=X, the same X)
//     --rom    /path/to/GAME.uze
//
// Options: --browser-hosts (the browser hosts and the native emulator joins;
// by default the native one hosts and the browser joins from the invite link),
// --version X (default: read from the native build), --seconds 10,
// --drop (after the speed check, cut the browser's connection for 8 s, twice:
// once closing it, once leaving it open but dead, as a lost Wi-Fi does; the
// match must go on both times; local test only),
// --min-fps 55, --headed (a visible Chrome window), --keep (keep the work folder).
//
// --site https://uzenet.us plays over the internet against a deployed site
// instead: its relay (UDP 43810), gateway, page, browser emulator and game
// library. --build is then not used; build --native with the version the
// site's emu_lobby/emulator.json names, and give a --rom from its library.
// The native emulator then hosts a private match (not listed, not announced)
// and the browser joins it from the invite link. Nothing is said in the site's
// public chat unless --chat is also given: then the page posts one message,
// marked as an automated test, and the native emulator must read it.
'use strict';

const assert = require('node:assert/strict');
const fs = require('node:fs');
const http = require('node:http');
const net = require('node:net');
const os = require('node:os');
const path = require('node:path');
const { spawn } = require('node:child_process');

const HERE = __dirname;
const RELAY_DIR = path.dirname(HERE);
const SITE_DIR = path.join(path.dirname(RELAY_DIR), 'uzenet-site');

function parseArgs() {
  const a = { seconds: 10, minFps: 55, headed: false, keep: false };
  const argv = process.argv.slice(2);
  for (let i = 0; i < argv.length; i++) {
    const k = argv[i];
    const v = () => argv[++i];
    if (k === '--chrome') a.chrome = v();
    else if (k === '--build') a.build = v();
    else if (k === '--native') a.native = v();
    else if (k === '--rom') a.rom = v();
    else if (k === '--version') a.version = v();
    else if (k === '--seconds') a.seconds = Number(v());
    else if (k === '--min-fps') a.minFps = Number(v());
    else if (k === '--headed') a.headed = true;
    else if (k === '--browser-hosts') a.browserHosts = true;
    else if (k === '--keep') a.keep = true;
    else if (k === '--site') a.site = new URL(v()).origin;
    else if (k === '--chat') a.chat = true;
    else if (k === '--drop') a.drop = true;
    else throw new Error('unknown option ' + k);
  }
  for (const k of ['chrome', 'native', 'rom'].concat(a.site ? [] : ['build']))
    if (!a[k]) throw new Error('--' + k + ' is required');
  if (a.chat && !a.site) throw new Error('--chat is for --site (the local test always checks the chat)');
  if (a.drop && a.site) throw new Error('--drop is for the local test');
  return a;
}

const sleep = ms => new Promise(r => setTimeout(r, ms));

async function waitFor(what, fn, timeoutMs = 30000, everyMs = 250) {
  const end = Date.now() + timeoutMs;
  let last;
  while (Date.now() < end) {
    last = await fn();
    if (last) return last;
    await sleep(everyMs);
  }
  throw new Error('timed out waiting for ' + what + (last !== undefined ? ' (last: ' + JSON.stringify(last) + ')' : ''));
}

function freePort() {
  return new Promise((resolve, reject) => {
    const s = net.createServer();
    s.listen(0, '127.0.0.1', () => { const p = s.address().port; s.close(() => resolve(p)); });
    s.on('error', reject);
  });
}

// Stands between the browser and the gateway so its connections can be lost.
class DropProxy {
  constructor(target) { this.target = target; this.down = null; this.pairs = new Set(); this.opened = 0; }
  listen(port) {
    this.server = net.createServer(client => {
      // While down, new connections fail, as they do with no network.
      if (this.down) { client.on('error', () => {}); client.destroy(); return; }
      this.opened++;
      const up = net.connect(this.target, '127.0.0.1');
      const pair = { client, up, dead: false };
      this.pairs.add(pair);
      client.on('data', d => { if (!pair.dead) up.write(d); });
      up.on('data', d => { if (!pair.dead) client.write(d); });
      const end = () => { if (pair.dead) return; this.pairs.delete(pair); client.destroy(); up.destroy(); };
      for (const s of [client, up]) { s.on('error', end); s.on('close', end); }
    });
    return new Promise(r => this.server.listen(port, '127.0.0.1', r));
  }
  // 'close' ends every connection; 'dead' leaves the browser's side open but
  // carries nothing on it ever again, also after up().
  drop(how) {
    this.down = how;
    for (const p of [...this.pairs]) {
      if (how === 'close') { p.client.destroy(); p.up.destroy(); } else { p.dead = true; p.up.destroy(); }
    }
  }
  up() { this.down = null; }
  close() { if (this.server) this.server.close(); for (const p of this.pairs) { p.client.destroy(); p.up.destroy(); } }
}

function copyDir(src, dst) {
  fs.mkdirSync(dst, { recursive: true });
  for (const e of fs.readdirSync(src, { withFileTypes: true })) {
    const s = path.join(src, e.name), d = path.join(dst, e.name);
    if (e.isDirectory()) copyDir(s, d); else if (e.isFile()) fs.copyFileSync(s, d);
  }
}

// ---- processes ------------------------------------------------------------

const children = [];
function run(cmd, args, logFile, opts = {}) {
  const out = fs.openSync(logFile, 'w');
  const p = spawn(cmd, args, Object.assign({ stdio: ['ignore', out, out] }, opts));
  children.push(p);
  return p;
}

// ---- static site ----------------------------------------------------------

// Serves the site, and a one-game library in the shape of uzenet-api's
// /api/roms, so the browser can take the match's game from the library.
function serveSite(root, port, rom) {
  const mime = { '.html': 'text/html', '.js': 'text/javascript', '.css': 'text/css', '.wasm': 'application/wasm',
    '.json': 'application/json' };
  const romBytes = fs.readFileSync(rom.file);
  const library = { roms: [{ id: 7, title: rom.title, version: 'test', build: 1, file_name: path.basename(rom.file),
    file_size: romBytes.length, sha256: require('node:crypto').createHash('sha256').update(romBytes).digest('hex') }] };
  const server = http.createServer((req, res) => {
    let p = decodeURIComponent(req.url.split('?')[0]);
    if (p === '/api/roms') { res.setHeader('Content-Type', 'application/json'); res.end(JSON.stringify(library)); return; }
    if (p === '/api/roms/7/download') { res.setHeader('Content-Type', 'application/octet-stream'); res.end(romBytes); return; }
    if (p.endsWith('/')) p += 'index.html';
    const file = path.resolve(root, '.' + p);
    if (!file.startsWith(root + path.sep)) { res.writeHead(403).end(); return; }
    fs.readFile(file, (err, data) => {
      if (err) { res.writeHead(404).end(); return; }
      res.setHeader('Content-Type', mime[path.extname(file)] || 'application/octet-stream');
      res.end(data);
    });
  });
  return new Promise(resolve => server.listen(port, '127.0.0.1', () => resolve(server)));
}

// ---- native emulator API --------------------------------------------------

class Api {
  constructor(sock) { this.sock = sock; this.buf = ''; this.waiters = []; this.lines = [];
    sock.setEncoding('utf8');
    sock.on('data', d => { this.buf += d; let i;
      while ((i = this.buf.indexOf('\n')) >= 0) { const line = this.buf.slice(0, i); this.buf = this.buf.slice(i + 1);
        const w = this.waiters.shift(); if (w) w(JSON.parse(line)); else this.lines.push(JSON.parse(line)); } });
  }
  read() { return this.lines.length ? Promise.resolve(this.lines.shift()) : new Promise(r => this.waiters.push(r)); }
  cmd(c) { this.sock.write(c + '\n'); return this.read(); }
  static async connect(port) {
    const sock = await waitFor('the emulator API', () => new Promise(resolve => {
      const s = net.connect(port, '127.0.0.1', () => resolve(s));
      s.on('error', () => resolve(null));
    }), 30000, 200);
    const api = new Api(sock);
    await api.read(); // greeting
    return api;
  }
}

// ---- Chrome over the DevTools protocol ------------------------------------

class Cdp {
  constructor(ws) { this.ws = ws; this.id = 0; this.pending = new Map(); this.consoleLines = [];
    ws.onmessage = ev => { const m = JSON.parse(ev.data);
      if (m.id && this.pending.has(m.id)) { const p = this.pending.get(m.id); this.pending.delete(m.id);
        m.error ? p.reject(new Error(m.error.message)) : p.resolve(m.result); }
      else if (m.method === 'Runtime.consoleAPICalled') this.consoleLines.push(m.params.args.map(x => x.value).join(' '));
      else if (m.method === 'Runtime.exceptionThrown') this.consoleLines.push('EXCEPTION ' + m.params.exceptionDetails.text);
    };
  }
  send(method, params = {}) {
    const id = ++this.id;
    this.ws.send(JSON.stringify({ id, method, params }));
    return new Promise((resolve, reject) => this.pending.set(id, { resolve, reject }));
  }
  async eval(expr) {
    const r = await this.send('Runtime.evaluate', { expression: expr, awaitPromise: true, returnByValue: true });
    if (r.exceptionDetails) throw new Error('page: ' + (r.exceptionDetails.exception && r.exceptionDetails.exception.description || r.exceptionDetails.text));
    return r.result.value;
  }
  static async launch(chrome, profile, headed) {
    const args = ['--remote-debugging-port=0', '--user-data-dir=' + profile, '--no-first-run', '--no-default-browser-check',
      '--mute-audio', '--autoplay-policy=no-user-gesture-required', '--disable-background-timer-throttling',
      '--disable-renderer-backgrounding', '--disable-backgrounding-occluded-windows', '--window-size=1100,1000'];
    if (!headed && !/headless-shell|headless_shell/.test(chrome)) args.push('--headless=new');
    if (process.getuid && process.getuid() === 0) args.push('--no-sandbox');
    args.push('about:blank');
    run(chrome, args, path.join(profile, '..', 'chrome.log'));
    const portFile = path.join(profile, 'DevToolsActivePort');
    const port = await waitFor('Chrome', () => fs.existsSync(portFile) && fs.readFileSync(portFile, 'utf8').split('\n')[0], 30000, 100);
    const pages = await waitFor('a Chrome page', async () => {
      try { return (await (await fetch('http://127.0.0.1:' + port + '/json/list')).json()).filter(t => t.type === 'page'); }
      catch (e) { return null; }
    });
    const ws = new WebSocket(pages[0].webSocketDebuggerUrl);
    await new Promise((resolve, reject) => { ws.onopen = resolve; ws.onerror = reject; });
    const cdp = new Cdp(ws);
    await cdp.send('Runtime.enable');
    await cdp.send('Page.enable');
    return cdp;
  }
}

// ---- the test -------------------------------------------------------------

async function main() {
  const a = parseArgs();
  const work = fs.mkdtempSync(path.join(os.tmpdir(), 'emu-lobby-browser-'));
  console.log('work folder', work);
  let server, proxy;
  try {
    // Site: the repo's pages, plus the browser build and the ROM.
    const site = path.join(work, 'site');
    const lobbyDir = path.join(site, 'emu_lobby');
    const [relayPort, wsPort, httpPort, apiPort] = await Promise.all([freePort(), freePort(), freePort(), freePort()]);
    let origin, lobby, wsArg;
    if (a.site) {
      origin = a.site;
      lobby = new URL(a.site).hostname;
      wsArg = '';
      const emu = await (await fetch(origin + '/emu_lobby/emulator.json')).json();
      a.version = a.version || emu.version;
      console.log('site', origin, 'browser emulator', emu.version);
    } else {
      copyDir(SITE_DIR, site);
      for (const f of ['cuzebox.js', 'cuzebox.wasm']) fs.copyFileSync(path.join(a.build, f), path.join(lobbyDir, f));
      origin = 'http://127.0.0.1:' + httpPort;
      lobby = '127.0.0.1:' + relayPort;
      let browserPort = wsPort;
      if (a.drop) { proxy = new DropProxy(wsPort); browserPort = await freePort(); await proxy.listen(browserPort); }
      wsArg = '&ws=' + encodeURIComponent('ws://127.0.0.1:' + browserPort + '/emu_lobby/ws');
      run(path.join(RELAY_DIR, 'uzenet-relay'), ['--bind', '127.0.0.1', '--port', String(relayPort), '--state-dir', work,
        '--gateway', '127.0.0.1'], path.join(work, 'relay.log'));
      run('python3', [path.join(RELAY_DIR, 'uzenet-relay-ws.py'), '--port', String(wsPort), '--relay-port', String(relayPort),
        '--allowed-origin', origin], path.join(work, 'gateway.log'));
    }
    const startSite = async title => { if (!a.site) server = await serveSite(site, httpPort, { file: a.rom, title }); };

    // Native host.
    const nativeDir = path.join(work, 'native');
    fs.mkdirSync(nativeDir);
    run(a.native, ['--headless', '--api-port', String(apiPort), '--config', path.join(nativeDir, 'config.cfg'), a.rom],
      path.join(work, 'native.log'), { cwd: nativeDir });
    const api = await Api.connect(apiPort);
    const srv = await api.cmd('NETPLAY_LOBBY SERVER ' + lobby);
    const version = a.version || srv.version;
    if (a.site) assert.equal(srv.version, version, 'build --native with the site\'s version');
    else fs.writeFileSync(path.join(lobbyDir, 'emulator.json'), JSON.stringify({ script: 'cuzebox.js', version }));
    const cdp = await Cdp.launch(a.chrome, path.join(work, 'chrome-profile'), a.headed);
    const pressReady = () => cdp.eval(`(() => { const b = document.getElementById('readyMatch');
      if (!b.disabled && b.textContent === 'Ready') b.click(); return b.textContent === 'Not ready'; })()`);
    // Load the library game with the native emulator's ROM file name.
    const loadLibraryRom = async () => {
      await waitFor('the game library', () => cdp.eval(`(() => { const b = document.getElementById('loadLibrary');
        return !!b && !b.disabled; })()`), 60000);
      assert.ok(await cdp.eval(`(async () => {
        const d = await (await fetch('/api/roms')).json();
        const g = (d.roms || d).find(r => r.file_name === ${JSON.stringify(path.basename(a.rom))});
        if (!g) return false;
        document.getElementById('libraryGame').value = String(g.id);
        document.getElementById('loadLibrary').click(); return true; })()`), 'the ROM is not in the site\'s game library');
      await waitFor('the game to load', () => cdp.eval(`!document.getElementById('hostMatch').disabled`), 30000);
    };
    // Lobby chat both ways: the page's chat box and NETPLAY_LOBBY CHAT. On a
    // deployed site only with --chat, and then only the page's one message.
    const chatCheck = async () => {
      if (a.site && !a.chat) return;
      // An empty chat says so (when the browser hosts, nothing was said yet).
      const empty = await waitFor('the chat to load', () => cdp.eval(`(() => {
        const l = document.getElementById('chatLog');
        return l.classList.contains('loaded') && (l.children.length ? 'has messages' : getComputedStyle(l, '::before').content); })()`), 15000);
      if (a.site) {
        const said = 'automated lobby test ' + new Date().toISOString().slice(0, 16) + ', please ignore';
        await cdp.eval(`document.getElementById('chatName').value = 'LobbyTest';
          document.getElementById('chatText').value = ${JSON.stringify(said)};
          document.getElementById('chatForm').requestSubmit(); true`);
        const got = await waitFor('the page\'s message in the native chat log', async () => {
          const l = await api.cmd('NETPLAY_LOBBY CHATLOG');
          return l.messages && l.messages.find(m => m.text === said); }, 20000, 1000);
        assert.equal(got.name, 'LobbyTest');
        console.log('chat on', origin + ': the native emulator read the page\'s message', JSON.stringify(said));
        return;
      }
      if (a.browserHosts) assert.match(empty, /No messages yet/);
      const n = 'native says hi ' + process.pid;
      assert.ok((await api.cmd('NETPLAY_LOBBY CHAT ' + n)).ok, 'native could not chat');
      await waitFor('the native message on the page', () => cdp.eval(
        `document.getElementById('chatLog').textContent.includes(${JSON.stringify(n)})`), 15000);
      await cdp.eval(`document.getElementById('chatName').value = 'Chrome';
        document.getElementById('chatText').value = 'browser says hi';
        document.getElementById('chatForm').requestSubmit(); true`);
      const seen = await waitFor('the page\'s message in the native chat log', async () => {
        const l = await api.cmd('NETPLAY_LOBBY CHATLOG');
        return l.messages && l.messages.find(m => m.text === 'browser says hi'); }, 15000, 500);
      assert.equal(seen.name, 'Chrome');
      console.log('chat: native and page each read the other\'s message');
    };

    if (!a.browserHosts) {
      await api.cmd('NETPLAY_LOBBY NOTE browser test');
      assert.ok((await api.cmd('NETPLAY_LOBBY HOST' + (a.site ? ' PRIVATE' : ''))).ok, 'native host could not open a match');
      const code = (await waitFor('the room code', async () => { const s = await api.cmd('NETPLAY_STATUS');
        return s.relay_ready && s.room_code ? s : null; })).room_code;
      const invite = await api.cmd('NETPLAY_LOBBY INVITE');
      const listed = (await api.cmd('NETPLAY_LOBBY LIST')).matches.find(m => m.code === code);
      assert.ok(a.site ? !listed : listed, a.site ? 'the private match is listed' : 'the match is not listed');
      const hostTitle = listed ? listed.title : '';
      console.log('native host opened', code, 'on version', version, 'invite', invite.link);
      await startSite(hostTitle);

      // Browser guest: open the invite link, as a friend would, with no game
      // loaded: joining takes it from the game library.
      await cdp.send('Page.navigate', { url: a.site ? invite.link :
        origin + '/emu_lobby/' + invite.link.slice(invite.link.indexOf('?')) + wsArg });
      if (!a.site) {
        const row = await waitFor('the match in the lobby list', () => cdp.eval(`(() => {
          const tr = [...document.querySelectorAll('#matchRows tr')].find(r => r.textContent.includes(${JSON.stringify(code)}));
          const b = tr && [...tr.querySelectorAll('button')].find(x => x.textContent === 'Join in browser');
          return b && !document.getElementById('loadLibrary').disabled ? tr.className + ' | ' + tr.textContent : null; })()`), 60000);
        assert.match(row, /invited/, 'the invited match is picked out');
        assert.match(row, /browser test/, 'the host\'s note is listed');
        assert.match(await cdp.eval(`document.getElementById('versionCounts').textContent`), /1 waiting/);
      } else {
        // A private match is not listed, so the page cannot know its game:
        // the friend loads it first, as the invite tells them to.
        await loadLibraryRom();
      }
      assert.equal(await cdp.eval(`document.getElementById('joinCode').value`), code);
      await chatCheck();
      if (!a.site) {
        // The native player asks for its game: the page offers to host it.
        assert.ok((await api.cmd('NETPLAY_LOBBY ASK')).ok, 'native could not ask for a game');
        const asked = await waitFor('the request on the page', () => cdp.eval(`(() => {
          const l = [...document.querySelectorAll('#chatLog .wantedPost')].pop();
          return l && l.querySelector('button') ? l.textContent : null; })()`), 15000);
        assert.match(asked, /wants to play .*Host it in browser/);
        console.log('chat:', asked);
      }
      // Join from the chat's announcement of the match (on a deployed site,
      // from the list: the chat there may have scrolled on).
      const joinFrom = a.site ? '' : '#chatLog .matchPost';
      if (!a.site) {
        const post = await waitFor('the match announced in the chat', () => cdp.eval(`(() => {
          const l = [...document.querySelectorAll('#chatLog .matchPost')].find(x => x.textContent.includes(${JSON.stringify(code)}));
          return l && l.querySelector('button') ? l.textContent : null; })()`), 15000);
        console.log('chat:', post);
        assert.match(post, /is hosting .* - browser test - room /);
      }
      await cdp.eval(`document.getElementById('playerName').value = 'Chrome';
        ${a.site ? "document.getElementById('joinMatch')" :
          "[...document.querySelectorAll(" + JSON.stringify(joinFrom + ' button') + ")].find(x => x.textContent === 'Join in browser')"}.click(); true`);

      // Both ready, the native host starts.
      await waitFor('the browser to connect', async () => (await api.cmd('NETPLAY_STATUS')).connected && pressReady(), 30000, 500);
      await api.cmd('NETPLAY_LOBBY READY 1');
      await waitFor('the host to start', async () => (await api.cmd('NETPLAY_LOBBY START')).ok, 15000, 500);
    } else {
      // Browser host: pick the game from the library, add a note, host.
      await startSite('Test game');
      await cdp.send('Page.navigate', { url: origin + '/emu_lobby/' + (wsArg ? '?' + wsArg.slice(1) : '') });
      await loadLibraryRom();
      await chatCheck();
      if (!a.site) {
        await cdp.eval(`document.getElementById('chatAsk').click(); true`);
        const want = await waitFor('the page\'s request in the native chat log', async () => {
          const l = await api.cmd('NETPLAY_LOBBY CHATLOG');
          return l.messages && l.messages.find(m => m.wanted && m.name === 'Chrome'); }, 15000, 500);
        assert.match(want.text, /^wants to play /);
        assert.match(await waitFor('the page to confirm', () => cdp.eval(`document.getElementById('chatStatus').textContent`)), /Asked for/);
        console.log('chat: native sees', JSON.stringify(want.name + ' ' + want.text));
      }
      await cdp.eval(`document.getElementById('playerName').value = 'Chrome';
        document.getElementById('matchNote').value = 'browser host'; document.getElementById('hostMatch').click(); true`);
      const invite = await waitFor('the invite link', () => cdp.eval(`document.getElementById('inviteUrl').value`), 30000);
      const code = new URL(invite).searchParams.get('code');
      console.log('browser host opened', code, 'on version', version, 'invite', invite);
      const listing = await waitFor('the match in the native lobby list', async () => {
        const l = await api.cmd('NETPLAY_LOBBY LIST'); return l.matches && l.matches.find(m => m.code === code); });
      assert.equal(listing.note, 'browser host');
      assert.equal(listing.host, 'Chrome');
      if (!a.site) {
        // The native emulator reads the announcement, with the code to join.
        const post = (await api.cmd('NETPLAY_LOBBY CHATLOG')).messages.find(m => m.match && m.code === code);
        assert.ok(post && post.name === 'Chrome' && /is hosting .* - browser host - room /.test(post.text), JSON.stringify(post));
        console.log('chat: native sees', JSON.stringify(post.name + ' ' + post.text));
      }
      assert.ok((await api.cmd('NETPLAY_LOBBY JOIN ' + code)).ok, 'native guest could not join');
      await waitFor('the native guest to connect', async () => (await api.cmd('NETPLAY_STATUS')).connected && pressReady(), 30000, 500);
      // The page tells the host (and chimes) when someone joins.
      assert.match(await waitFor('the joined notice', () => cdp.eval(`document.getElementById('chatStatus').textContent`), 10000),
        /joined your match/);
      await api.cmd('NETPLAY_LOBBY READY 1');
      await waitFor('the browser host to start', () => cdp.eval(`(() => { const b = document.getElementById('startMatch');
        if (b.disabled) return false; b.click(); return true; })()`), 15000, 500);
    }
    await waitFor('both to play', async () => (await api.cmd('NETPLAY_STATUS')).session_started &&
      cdp.eval(`document.getElementById('emuStatus').textContent.startsWith('Playing')`), 30000, 500);
    console.log('match started:', await cdp.eval(`document.getElementById('emuStatus').textContent`));
    // Each side shows the name the other player typed.
    const bst = JSON.parse(await cdp.eval(`Module.ccall('netplay_web_status', 'string', [], [])`));
    const peerNames = { native: (await api.cmd('NETPLAY_STATUS')).peer_name, browser: bst.peer_name };
    console.log('names seen: by native', JSON.stringify(peerNames.native), 'by browser', JSON.stringify(peerNames.browser),
      '(browser\'s own name', JSON.stringify(bst.local_name) + ')');
    assert.equal(peerNames.native, 'Chrome', 'the native emulator shows the browser player\'s name');

    // Let it settle, then measure.
    await sleep(2000);
    // Each side's counter is timed by when its own reply arrived.
    const timed = p => { const t0 = Date.now(); return p.then(v => ({ v, t: (t0 + Date.now()) / 2 })); };
    const sample = async () => {
      const [native, browser] = await Promise.all([timed(api.cmd('NETPLAY_STATUS').then(s => s.runtime.frame)),
        timed(cdp.eval('Module._main_web_frame_count()'))]);
      return { native, browser };
    };
    const s0 = await sample();
    await sleep(a.seconds * 1000);
    const s1 = await sample();
    const secs = (s1.native.t - s0.native.t) / 1000;
    const nativeFps = (s1.native.v - s0.native.v) / secs;
    const browserFps = (s1.browser.v - s0.browser.v) * 1000 / (s1.browser.t - s0.browser.t);
    const st = await api.cmd('NETPLAY_STATUS');
    console.log('over %s s: native %s fps, browser %s fps, ping %s ms, notice %j, browser status %j',
      secs.toFixed(1), nativeFps.toFixed(1), browserFps.toFixed(1), st.ping_ms, st.notice,
      await cdp.eval(`document.getElementById('emuStatus').textContent`));
    assert.ok(st.connected && !st.desync, 'the match is still connected and in step');
    assert.ok(nativeFps >= a.minFps, 'the match ran at ' + nativeFps.toFixed(1) + ' fps, below ' + a.minFps);
    if (a.drop) {
      const look = async () => { const n = await api.cmd('NETPLAY_STATUS');
        return { native: n.runtime.frame, browser: await cdp.eval('Module._main_web_frame_count()'), started: n.session_started,
          quiet: n.peer_quiet_ms, notice: n.notice, page: await cdp.eval(`document.getElementById('emuStatus').textContent`) }; };
      for (const how of ['close', 'dead']) {
        const opened = proxy.opened;
        proxy.drop(how);
        await sleep(8000);
        const during = await look();
        console.log('drop (' + how + ') after 8 s:', JSON.stringify(during));
        assert.match(during.page, /^Connection lost\. Waiting for /, 'the page says it is waiting');
        proxy.up();
        const t0 = Date.now();
        let now = during;
        while (Date.now() - t0 < 30000) {
          now = await look();
          if (!now.started || (now.native > during.native + 120 && now.browser > during.browser + 120)) break;
          await sleep(250);
        }
        console.log('drop (' + how + ') ' + ((Date.now() - t0) / 1000).toFixed(1) + ' s after the network is back:', JSON.stringify(now),
          'new connections', proxy.opened - opened);
        assert.ok(now.started && now.native > during.native + 120 && now.browser > during.browser + 120,
          'the match did not go on after a drop (' + how + ')');
        await sleep(3000);
        assert.ok(!(await api.cmd('NETPLAY_STATUS')).peer_quiet_ms, 'the browser is quiet again after a drop (' + how + ')');
        assert.match(await cdp.eval(`document.getElementById('emuStatus').textContent`), /^Playing /);
      }
    }
    console.log('PASS');
    await cdp.eval(`document.getElementById('leaveMatch').click(); true`).catch(() => {});
  } catch (e) {
    console.error('FAIL', e.message);
    process.exitCode = 1;
  } finally {
    if (server) server.close();
    if (proxy) proxy.close();
    for (const c of children) { try { c.kill(); } catch (e) { /* already gone */ } }
    await sleep(300);
    if (!a.keep && process.exitCode !== 1) fs.rmSync(work, { recursive: true, force: true });
  }
}

if (require.main === module) main();
else module.exports = { Cdp, waitFor, sleep };
