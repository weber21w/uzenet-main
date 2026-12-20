/* GPL-3.0-or-later. Real cartridge loading for the dedicated browser preview. */
'use strict';
var Module = {
  canvas: document.getElementById('canvas'),
  print: console.log,
  printErr: console.error,
  preRun: [function () {
    // The pinned runtime mounts IDBFS at /user. Give this preview its own DB,
    // preserving preferences and files belonging to the other emulator pages.
    const mount = Module.FS.mount;
    Module.FS.mount = function (type, options, path) {
      if (path === '/user') {
        const getDB = type.getDB;
        type.getDB = (name, callback) => getDB('/uzenet-browser' + name, callback);
        Module.browserStorageIsolated = true;
      }
      return mount(type, options, path);
    };
  }],
  locateFile: (path, prefix) => prefix + path + (path.endsWith('.wasm') ? '?v=uzeweb3' : ''),
  onAbort: error => { document.getElementById('status').textContent = 'Emulator error: ' + error; },
  onRuntimeInitialized: function () {
    const configPath = '/user/config.cfg';
    let config = '';
    try { config = Module.FS.readFile(configPath, {encoding:'utf8'}); } catch (_) {}
    const required = {SpiRamPagesMode:3, ResidentBootloader:1, SerialRoute:0, Baud:9600, RenderPath:2};
    for (const [key, value] of Object.entries(required)) {
      const pattern = new RegExp('^' + key + '=.*$', 'm');
      config = pattern.test(config) ? config.replace(pattern, key + '=' + value) : config + '\n' + key + '=' + value + '\n';
    }
    Module.FS.writeFile(configPath, config);
    Module.ready = true;
    document.getElementById('rom').disabled = false;
    document.getElementById('reloadRom').disabled = false;
    document.getElementById('fullscreen').disabled = !document.fullscreenEnabled;
    document.dispatchEvent(new Event('uzeweb-emulator-ready'));
  }
};

(() => {
  const progress = document.getElementById('status');
  const reload = document.getElementById('reloadRom');
  const upload = document.getElementById('rom');
  const maxBytes = 2 * 1024 * 1024;
  const identity = new TextEncoder().encode('UZROMID1UZWEB001');
  let loading = false, inputGeneration = 0;
  const focus = () => Module.canvas.focus({preventScroll:true});
  function isBrowser(bytes) {
    if (bytes.length < 512 || new TextDecoder('latin1').decode(bytes.subarray(0,6)) !== 'UZEBOX') return false;
    const size = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength).getUint32(8, true);
    if (!size || size > 61440 || bytes.length < 512 + size) return false;
    for (let i=512; i + 20 <= 512 + size; i++) {
      if (identity.every((b,j) => bytes[i+j] === b)) return true;
    }
    return false;
  }
  async function install(bytes, label, metadata) {
    if (!isBrowser(bytes)) throw new Error('Choose a Uzenet Browser UZE cartridge (UZWEB001).');
    document.dispatchEvent(new CustomEvent('uzenet-rom-change', {detail:{roomRomId:'UZWEB001'}}));
    // Keep the complete padded ROM and appended assets under the filename used
    // by BrowserAssetsLoad. The emulator mounts this full file as its SD image.
    const path = '/user/roms/UZEBROWS.UZE';
    Module.FS.writeFile(path, bytes);
    if (!Module.ccall('mainui_load_rom_file', 'number', ['string'], [path])) throw new Error('The emulator could not load this cartridge.');
    if (!Module._web_browser_inputs) throw new Error('Reload to install the browser input update.');
    const generation = ++inputGeneration;
    const configureInputs = () => {
      if (generation !== inputGeneration) return;
      if (!Module._web_browser_inputs()) requestAnimationFrame(configureInputs);
    };
    requestAnimationFrame(configureInputs);
    Module.browserRom = metadata || {room_rom_id:'UZWEB001', file_size:bytes.length};
    Module.browserLoaded = true;
    const source = document.getElementById('browserSource');
    source.href = metadata && Number.isSafeInteger(metadata.build) && metadata.build > 0
      ? '/downloads/uzenet-browser-build' + metadata.build + '/source.tar.gz' : '/roms.html#uzenet-browser';
    progress.textContent = 'Loaded ' + label + '. Connect browser to go online.';
    document.dispatchEvent(new CustomEvent('uzeweb-rom-ready', {detail:Module.browserRom}));
    focus();
    try { await Module.flushStorage(); } catch (_) { progress.textContent += ' Browser storage is unavailable; this session can still run.'; }
  }
  async function current() {
    if (loading || !Module.ready) return;
    loading = true; reload.disabled = upload.disabled = true;
    try {
      progress.textContent = 'Looking up the current browser release…';
      const response = await fetch('/api/roms', {cache:'no-store', credentials:'same-origin'});
      if (!response.ok) throw new Error('The ROM catalog is unavailable. You can load a downloaded browser cartridge.');
      const catalog = await response.json();
      const game = (catalog.roms || []).find(item => item.room_rom_id === 'UZWEB001');
      if (!game || !Number.isSafeInteger(game.id) || !Number.isSafeInteger(game.file_size) || game.file_size < 512 || game.file_size > maxBytes || !/^[0-9a-f]{64}$/.test(game.sha256)) throw new Error('A valid browser release is not available in the catalog.');
      progress.textContent = 'Downloading Uzenet Browser build ' + game.build + '…';
      const download = await fetch('/api/roms/' + game.id + '/download', {credentials:'same-origin', cache:'no-store'});
      if (!download.ok) throw new Error('The browser download failed. Sign in or try again.');
      const bytes = new Uint8Array(await download.arrayBuffer());
      if (bytes.length !== game.file_size) throw new Error('The browser download was incomplete. Try loading it again.');
      const digest = Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256', bytes)), b => b.toString(16).padStart(2,'0')).join('');
      if (digest !== game.sha256) throw new Error('The browser download checksum did not match. Try loading it again.');
      await install(bytes, 'Uzenet Browser ' + game.version + ', build ' + game.build, game);
    } catch (error) { progress.textContent = error.message; }
    finally { loading = false; reload.disabled = upload.disabled = false; }
  }
  reload.addEventListener('click', current);
  upload.addEventListener('change', async event => {
    const file = event.target.files[0];
    if (!file || !Module.ready || loading) return;
    if (file.size > maxBytes) { progress.textContent = 'That file is too large for a browser cartridge.'; return; }
    loading = true; reload.disabled = upload.disabled = true;
    try { await install(new Uint8Array(await file.arrayBuffer()), file.name); }
    catch (error) { progress.textContent = error.message; }
    finally { loading = false; reload.disabled = upload.disabled = false; }
  });
  document.addEventListener('uzeweb-emulator-ready', () => {
    // onRuntimeInitialized precedes main(). Run loading after main has started.
    setTimeout(current, 0);
  });
  const screen = document.getElementById('screen');
  const fullscreen = document.getElementById('fullscreen');
  let scroll = null;
  function aspect() { screen.style.setProperty('--canvas-aspect', Module.canvas.width / Module.canvas.height); }
  Module.canvas.addEventListener('pointerdown', focus);
  new MutationObserver(aspect).observe(Module.canvas, {attributes:true, attributeFilter:['width','height']});
  fullscreen.addEventListener('click', async () => {
    try {
      if (document.fullscreenElement) await document.exitFullscreen();
      else { scroll = [window.scrollX, window.scrollY]; aspect(); await screen.requestFullscreen(); }
      focus();
    } catch (error) { scroll = null; progress.textContent = 'Fullscreen unavailable: ' + error.message; }
  });
  document.addEventListener('fullscreenchange', () => {
    fullscreen.textContent = document.fullscreenElement ? 'Exit fullscreen' : 'Fullscreen';
    if (!document.fullscreenElement && scroll) {
      const position = scroll; scroll = null;
      requestAnimationFrame(() => { window.scrollTo(...position); focus(); });
    }
  });
  document.addEventListener('visibilitychange', () => { if (document.hidden && Module.ready) Module.flushStorage().catch(() => {}); });
})();

// Keep address shortcuts inside the focused emulator; SDL still receives them.
document.addEventListener('keydown',event=>{
 if(document.activeElement===Module.canvas && ((event.ctrlKey&&event.code==='KeyL')||event.key==='F6'))event.preventDefault();
},true);
