// UzeNet emulator lobby page.
//
// Lists netplay matches from uzenet-relay over its WebSocket gateway
// (uzenet-relay-ws, served at /emu_lobby/ws), using the binary protocol in
// uzenet-relay/uzenet_relay_protocol.h. If a netplay-enabled browser build of
// CUzeboxEX is installed next to this page (emulator.json), it can host and
// join matches too; its UDP socket goes over the same gateway.
//
// Query parameters: ws=<url> uses another gateway, crc=<hex> lists one game,
// rom=<same-site path> loads that ROM into the browser emulator, code=<room>
// fills in the room code.
(function () {
  'use strict';

  var MAGIC = 0x555A524C;
  var HDR = 24;
  var LOBBY_LIST_REQ = 0x16;
  var LOBBY_LIST = 0x38;
  var ERROR = 0x3F;
  var FLAG_IN_PROGRESS = 0x40;
  var INCLUDE_FULL = 0x01;
  var ENTRY = 112;
  var PAGE = 10;
  var MAX_ROWS = 200;
  var REFRESH_MS = 5000;

  var params = new URLSearchParams(location.search);
  var wsUrl = params.get('ws') ||
    ((location.protocol === 'https:' ? 'wss://' : 'ws://') + location.host + '/emu_lobby/ws');
  var crcFilter = (parseInt(params.get('crc') || '0', 16) >>> 0) || 0;

  function $(id) { return document.getElementById(id); }
  var latin1 = new TextDecoder('latin1');

  // ---- relay protocol ----------------------------------------------------

  function packet(type, payload) {
    var buf = new Uint8Array(HDR + payload.length);
    var dv = new DataView(buf.buffer);
    dv.setUint32(0, MAGIC);
    dv.setUint8(4, 1);
    dv.setUint8(5, type);
    dv.setUint8(7, HDR);
    dv.setUint16(20, payload.length);
    buf.set(payload, HDR);
    return buf;
  }

  function lobbyListReq(offset, includeFull) {
    var p = new Uint8Array(40);
    var dv = new DataView(p.buffer);
    dv.setUint32(0, crcFilter);
    dv.setUint16(4, offset);
    dv.setUint8(6, PAGE);
    dv.setUint8(7, includeFull ? INCLUDE_FULL : 0);
    return packet(LOBBY_LIST_REQ, p);
  }

  function cstr(bytes, off, len) {
    var end = off;
    while (end < off + len && bytes[end] !== 0) end++;
    return latin1.decode(bytes.subarray(off, end));
  }

  function hex8(n) { return ('00000000' + (n >>> 0).toString(16).toUpperCase()).slice(-8); }

  // ---- lobby list --------------------------------------------------------

  var ws = null;
  var wsBackoff = 1000;
  var pending = null;       // rows being collected for the current refresh
  var pendingIncludeFull = false;
  var matches = [];
  var listedAt = 0;
  var refreshTimer = null;
  var lobbyUnsupported = false;

  function setMessage(text) { $('lobbyMessage').textContent = text; }

  function connect() {
    setMessage('Connecting to the lobby…');
    try {
      ws = new WebSocket(wsUrl, 'binary');
    } catch (e) {
      setMessage('Cannot reach the lobby: ' + e.message);
      return;
    }
    ws.binaryType = 'arraybuffer';
    ws.onopen = function () { wsBackoff = 1000; refresh(); };
    ws.onmessage = function (ev) { if (ev.data instanceof ArrayBuffer) onPacket(new Uint8Array(ev.data)); };
    ws.onclose = function () {
      ws = null;
      pending = null;
      setMessage('Lost the lobby connection; retrying…');
      setTimeout(connect, wsBackoff);
      wsBackoff = Math.min(wsBackoff * 2, 30000);
    };
  }

  function refresh() {
    if (!ws || ws.readyState !== WebSocket.OPEN) return;
    clearTimeout(refreshTimer);
    refreshTimer = setTimeout(refresh, REFRESH_MS);
    if (pending && Date.now() - pending.started < 4000) return;
    pendingIncludeFull = $('showPlaying').checked;
    pending = { rows: [], started: Date.now() };
    ws.send(lobbyListReq(0, pendingIncludeFull));
  }

  function onPacket(b) {
    if (b.length < HDR) return;
    var dv = new DataView(b.buffer, b.byteOffset, b.byteLength);
    if (dv.getUint32(0) !== MAGIC) return;
    var type = b[5];
    var hlen = b[7] || HDR;
    var plen = dv.getUint16(20);
    if (hlen + plen > b.length) return;
    var p = b.subarray(hlen, hlen + plen);
    var pv = new DataView(p.buffer, p.byteOffset, p.byteLength);
    if (type === ERROR) {
      // Relays from before the emulator lobby answer LOBBY_LIST_REQ this way.
      if (pending) {
        pending = null;
        lobbyUnsupported = true;
        setMessage('This server\'s relay does not have the emulator lobby yet.');
      }
      return;
    }
    if (type !== LOBBY_LIST || p.length < 8 || !pending) return;
    var total = pv.getUint16(0);
    var offset = pv.getUint16(2);
    var count = p[4];
    for (var i = 0; i < count && 8 + (i + 1) * ENTRY <= p.length; i++) {
      var o = 8 + i * ENTRY;
      pending.rows.push({
        code: cstr(p, o, 8),
        host: cstr(p, o + 8, 16),
        title: cstr(p, o + 24, 48),
        crc: pv.getUint32(o + 72),
        version: cstr(p, o + 76, 32),
        age: pv.getUint16(o + 108),
        members: p[o + 110],
        playing: (p[o + 111] & FLAG_IN_PROGRESS) !== 0
      });
    }
    var next = offset + count;
    if (count > 0 && next < total && pending.rows.length < MAX_ROWS) {
      ws.send(lobbyListReq(next, pendingIncludeFull));
      return;
    }
    matches = pending.rows;
    pending = null;
    lobbyUnsupported = false;
    listedAt = Date.now();
    render();
  }

  function ageText(s) {
    if (s < 60) return s + 's';
    if (s < 3600) return Math.floor(s / 60) + 'm';
    return Math.floor(s / 3600) + 'h ' + Math.floor((s % 3600) / 60) + 'm';
  }

  function render() {
    var versionSel = $('filterVersion');
    var chosen = versionSel.value;
    var versions = {};
    matches.forEach(function (m) { if (m.version) versions[m.version] = true; });
    if (emu.version) versions[emu.version] = true;
    if (chosen) versions[chosen] = true;
    versionSel.textContent = '';
    versionSel.appendChild(new Option('All versions', ''));
    Object.keys(versions).sort().reverse().forEach(function (v) {
      versionSel.appendChild(new Option(v + (v === emu.version ? ' (browser emulator)' : ''), v));
    });
    versionSel.value = chosen;

    var text = $('filterText').value.trim().toLowerCase();
    var shown = matches.filter(function (m) {
      if (chosen && m.version !== chosen) return false;
      if (text && (m.title + ' ' + m.host + ' ' + m.code).toLowerCase().indexOf(text) < 0) return false;
      return true;
    });
    var waiting = shown.filter(function (m) { return !m.playing; }).length;

    // Rebuild the rows only when the matches change, so buttons do not move
    // under the pointer on every refresh; otherwise just update the ages.
    var key = JSON.stringify([emu.ready, emu.version, shown.map(function (m) {
      return [m.code, m.title, m.host, m.version, m.crc, m.playing];
    })]);
    if (key === renderedKey) {
      shown.forEach(function (m, i) {
        if (statusCells[i]) statusCells[i].textContent = m.playing ? 'Being played' : 'Waiting ' + ageText(m.age);
      });
    } else {
      renderedKey = key;
      buildRows(shown);
    }
    $('matchTable').hidden = shown.length === 0;
    if (lobbyUnsupported) return;
    if (matches.length === 0) {
      setMessage(crcFilter ? 'No matches for this game are waiting. Host one and it shows up here.'
        : 'No matches are waiting. Host one from CUzeboxEX or below and it shows up here.');
    } else {
      setMessage(waiting + (waiting === 1 ? ' match is' : ' matches are') + ' waiting' +
        (shown.length < matches.length ? ' (' + (matches.length - shown.length) + ' hidden by filters)' : '') +
        '. Updated ' + new Date(listedAt).toLocaleTimeString() + '.');
    }
  }

  var renderedKey = '';
  var statusCells = [];

  function buildRows(shown) {
    var rows = $('matchRows');
    rows.textContent = '';
    statusCells = [];
    shown.forEach(function (m) {
      var tr = document.createElement('tr');
      if (m.playing) tr.className = 'playing';
      function cell(t, cls) {
        var td = document.createElement('td');
        td.textContent = t;
        if (cls) td.className = cls;
        tr.appendChild(td);
        return td;
      }
      var game = cell(m.title || 'Unknown game');
      game.title = 'ROM CRC ' + hex8(m.crc);
      cell(m.host || '—');
      cell(m.version || 'unknown');
      statusCells.push(cell(m.playing ? 'Being played' : 'Waiting ' + ageText(m.age)));
      cell(m.code, 'code');
      var actions = cell('');
      if (!m.playing) {
        var copy = document.createElement('button');
        copy.type = 'button';
        copy.className = 'btn';
        copy.textContent = 'Copy code';
        copy.onclick = function () {
          (navigator.clipboard ? navigator.clipboard.writeText(m.code) : Promise.reject())
            .then(function () { copy.textContent = 'Copied'; }, function () { copy.textContent = m.code; });
        };
        actions.appendChild(copy);
        if (emu.ready && m.version === emu.version) {
          var play = document.createElement('button');
          play.type = 'button';
          play.className = 'btn';
          play.textContent = 'Join in browser';
          play.onclick = function () { $('joinCode').value = m.code; joinMatch(m); };
          actions.appendChild(document.createTextNode(' '));
          actions.appendChild(play);
        }
      }
      rows.appendChild(tr);
    });
  }

  $('refresh').onclick = function () { pending = null; refresh(); };
  $('showPlaying').onchange = function () { pending = null; refresh(); };
  $('filterText').oninput = render;
  $('filterVersion').onchange = render;

  // ---- browser emulator --------------------------------------------------

  var emu = { ready: false, version: '', romLoaded: false, crc: 0, role: '', peerName: '', poll: null };
  var buttons = ['romFile', 'hostMatch', 'joinMatch', 'readyMatch', 'startMatch', 'leaveMatch'];

  function emuStatus(text) { $('emuStatus').textContent = text; }

  function call(name, ret, types, args) {
    return Module.ccall(name, ret, types || [], args || []);
  }

  function status() {
    try { return JSON.parse(call('netplay_web_status', 'string')); } catch (e) { return null; }
  }

  function lobbyHostName() {
    // The emulator only needs a name it can resolve; Module.websocket.url
    // sends every packet to this page's gateway.
    return location.hostname || 'uzenet.us';
  }

  function applyName() {
    var name = $('playerName').value.trim().replace(/[^\x20-\x7e]/g, '').slice(0, 12);
    try { localStorage.setItem('emuLobbyName', name); } catch (e) { /* storage blocked */ }
    if (name) call('netplay_web_set_name', null, ['string'], [name]);
  }

  async function loadRom(name, bytes) {
    var path = '/user/roms/' + name.replace(/[^a-zA-Z0-9_.-]/g, '_');
    Module.FS.writeFile(path, bytes);
    if (!call('mainui_load_rom_file', 'number', ['string'], [path])) {
      emuStatus('Could not load ' + name + '.');
      return;
    }
    var st = status();
    emu.romLoaded = true;
    emu.crc = st ? parseInt(st.rom_crc, 16) >>> 0 : 0;
    emuStatus('Loaded ' + name + ' (CRC ' + hex8(emu.crc) + '). Host a match or join one.');
    updateButtons(st);
    Module.canvas.focus({ preventScroll: true });
  }

  function romTitle() {
    var name = call('mainui_get_current_rom_name', 'string') || 'Uzebox game';
    return name.replace(/^.*[\\/]/, '').replace(/\.(uze|hex)$/i, '');
  }

  function hostMatch() {
    if (!emu.romLoaded) { emuStatus('Load the game first.'); return; }
    applyName();
    if (!call('netplay_web_host', 'number', ['string', 'string'], [lobbyHostName(), romTitle()])) {
      emuStatus('Could not open a match.');
      return;
    }
    emu.role = 'host';
    emuStatus('Opening a match…');
    startPolling();
  }

  function joinMatch(m) {
    var code = $('joinCode').value.trim().toUpperCase();
    if (!emu.romLoaded) { emuStatus('Load the game first.'); return; }
    if (!code) { emuStatus('Type the room code from the list or from the host.'); return; }
    if (m && m.crc && emu.crc && m.crc !== emu.crc) {
      emuStatus('That match runs a different ROM (CRC ' + hex8(m.crc) + '); you loaded CRC ' + hex8(emu.crc) + '.');
      return;
    }
    applyName();
    if (!call('netplay_web_join', 'number', ['string', 'string'], [lobbyHostName(), code])) {
      emuStatus('Could not join ' + code + '.');
      return;
    }
    emu.role = 'guest';
    emu.peerName = (m && m.host) || '';
    emuStatus('Joining ' + code + '…');
    startPolling();
  }

  function startPolling() {
    clearInterval(emu.poll);
    emu.poll = setInterval(function () { updateButtons(status()); }, 500);
    updateButtons(status());
  }

  function updateButtons(st) {
    var inMatch = !!emu.role;
    $('romFile').disabled = !emu.ready || inMatch;
    $('hostMatch').disabled = !emu.ready || inMatch || !emu.romLoaded;
    $('joinMatch').disabled = !emu.ready || inMatch || !emu.romLoaded;
    $('leaveMatch').disabled = !inMatch;
    var connected = !!(st && st.connected);
    var started = !!(st && st.session_started);
    $('readyMatch').disabled = !connected || started;
    $('readyMatch').textContent = st && st.local_ready ? 'Not ready' : 'Ready';
    $('startMatch').disabled = !(connected && !started && emu.role === 'host' && st.local_ready && st.peer_ready);
    if (!inMatch || !st) return;
    // The peer's lobby name is cleared once play starts; keep showing it.
    if (st.peer_name) emu.peerName = st.peer_name;
    var peer = emu.peerName || 'the other player';
    var text;
    if (started) {
      text = 'Playing ' + peer + (st.ping_ms ? ' · ping ' + st.ping_ms + ' ms' : '') + '.';
    } else if (connected) {
      text = 'Connected to ' + peer + '. ' + (st.local_ready ? 'You are ready. ' : 'Press Ready. ') +
        (st.peer_ready ? peer + ' is ready. ' : 'Waiting for ' + peer + ' to be ready. ') +
        (emu.role === 'host' ? 'Press Start when you both are.' : 'The host starts the match.');
    } else if (st.relay_ready && st.room_code) {
      text = emu.role === 'host'
        ? 'Match open: room code ' + st.room_code + '. It is listed above until someone joins.'
        : 'In room ' + st.room_code + ', connecting to the host…';
    } else {
      text = emu.role === 'host' ? 'Opening a match…' : 'Joining…';
    }
    if (st.notice) text += ' (' + st.notice + ')';
    emuStatus(text);
  }

  function leaveMatch() {
    call('netplay_web_leave', null);
    clearInterval(emu.poll);
    emu.poll = null;
    emu.role = '';
    emu.peerName = '';
    emuStatus('Left the match.');
    updateButtons(status());
  }

  async function setupEmulator() {
    var manifest;
    try {
      var r = await fetch('emulator.json', { cache: 'no-cache' });
      if (!r.ok) throw new Error(r.status);
      manifest = await r.json();
      if (!manifest.script) throw new Error('no script');
    } catch (e) {
      $('emuUnavailable').textContent = 'Browser play is not installed on this server yet. ' +
        'Players using CUzeboxEX can still use the list above.';
      return;
    }
    $('emuUnavailable').hidden = true;
    $('emuArea').hidden = false;
    emu.version = manifest.version || '';
    $('emuVersion').textContent = emu.version || '(unknown version)';
    try { $('playerName').value = localStorage.getItem('emuLobbyName') || ''; } catch (e) { /* storage blocked */ }
    if (params.get('code')) $('joinCode').value = params.get('code').toUpperCase();
    buttons.forEach(function (id) { $(id).disabled = true; });

    // SDL renames the document after its window; keep this page's title.
    var pageTitle = document.title;
    new MutationObserver(function () {
      if (document.title !== pageTitle) document.title = pageTitle;
    }).observe(document.head, { childList: true, subtree: true, characterData: true });

    window.Module = {
      canvas: $('canvas'),
      // Emscripten sends every UDP socket over this WebSocket URL.
      websocket: { url: wsUrl, subprotocol: 'binary' },
      print: console.log,
      printErr: console.error,
      onAbort: function (what) { emuStatus('Emulator error: ' + what); },
      onRuntimeInitialized: function () {
        emu.ready = true;
        emuStatus('Emulator ready. Load your copy of the game.');
        updateButtons(null);
        render();
        var rom = params.get('rom');
        if (rom) {
          var url = new URL(rom, location.href);
          if (url.origin === location.origin) {
            fetch(url).then(function (r) { return r.ok ? r.arrayBuffer() : Promise.reject(r.status); })
              .then(function (b) { return loadRom(url.pathname.replace(/^.*\//, ''), new Uint8Array(b)); })
              .catch(function (e) { emuStatus('Could not fetch ' + rom + ': ' + e); });
          }
        }
      }
    };
    var s = document.createElement('script');
    s.src = manifest.script;
    s.async = true;
    s.onerror = function () { emuStatus('Could not load the emulator.'); };
    document.body.appendChild(s);
  }

  $('romFile').onchange = async function (e) {
    var f = e.target.files[0];
    if (f) await loadRom(f.name, new Uint8Array(await f.arrayBuffer()));
  };
  $('hostMatch').onclick = hostMatch;
  $('joinMatch').onclick = function () {
    var code = $('joinCode').value.trim().toUpperCase();
    joinMatch(matches.filter(function (m) { return m.code === code; })[0]);
  };
  $('readyMatch').onclick = function () {
    var st = status();
    call('netplay_web_ready', null, ['number'], [st && st.local_ready ? 0 : 1]);
    updateButtons(status());
  };
  $('startMatch').onclick = function () {
    if (!call('netplay_web_start', 'number')) emuStatus('The match cannot start yet.');
    updateButtons(status());
  };
  $('leaveMatch').onclick = leaveMatch;
  $('canvas').addEventListener('pointerdown', function () { Module.canvas.focus({ preventScroll: true }); });
  window.addEventListener('pagehide', function () { if (emu.role) call('netplay_web_leave', null); });

  connect();
  setupEmulator();
})();
