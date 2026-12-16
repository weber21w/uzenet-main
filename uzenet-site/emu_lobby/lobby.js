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
  var LIST_WATCHERS = 0x04;
  var ENTRY = 144;
  var PAGE = 8;
  var NOTE_LEN = 32;
  var MAX_ROWS = 200;
  var REFRESH_MS = 5000;
  var CHAT_REQ = 0x17;
  var LOBBY_CHAT = 0x39;
  var CHAT_ENTRY = 144;
  var CHAT_TEXT_LEN = 120;
  var NAME_LEN = 16;
  var ERR_UNSUPPORTED = 2;
  var ERR_CHAT_LIMIT = 12;
  var ERR_CHAT_OFF = 13;
  var ERR_CHAT_REFUSED = 14;
  var ERR_NAME_TAKEN = 15;
  var CHAT_POLL_MS = 3000;
  var CHAT_POLL_HIDDEN_MS = 15000;
  var CHAT_MAX_LINES = 200;
  var CHAT_FLAG_MATCH = 0x01;
  var CHAT_FLAG_WANTED = 0x02;
  var RANKINGS_REQ = 0x1C;
  var RANKINGS = 0x3D;
  var RANK_ENTRY = 32;
  var RANK_PAGE = 8;
  var RANK_REFRESH_MS = 30000;
  var STATS_REQ = 0x1E;
  var STATS = 0x3E;
  var STATS_DAYS = 7;
  var STATS_REFRESH_MS = 300000;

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
    dv.setUint8(7, (includeFull ? INCLUDE_FULL : 0) | LIST_WATCHERS);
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
  var matches = [];         // waiting and in-progress matches, for the counts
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
    ws.onopen = function () { wsBackoff = 1000; refresh(); chatPoll(); rankRefresh(); statsRefresh(); };
    ws.onmessage = function (ev) { if (ev.data instanceof ArrayBuffer) onPacket(new Uint8Array(ev.data)); };
    ws.onclose = function () {
      ws = null;
      pending = null;
      chat.pending = null;
      rank.pending = null;
      stats.pending = 0;
      setMessage('Lost the lobby connection; retrying…');
      setTimeout(connect, wsBackoff);
      wsBackoff = Math.min(wsBackoff * 2, 30000);
    };
  }

  function refresh() {
    if (!ws || ws.readyState !== WebSocket.OPEN) return;
    clearTimeout(refreshTimer);
    // One request at a time: relay errors do not say which request they
    // answer, so a chat error must not be taken for a list error.
    if (chatBusy() || rankBusy() || statsBusy()) { refreshTimer = setTimeout(refresh, 250); return; }
    refreshTimer = setTimeout(refresh, REFRESH_MS);
    if (pending && Date.now() - pending.started < 4000) return;
    // Always fetch matches being played too: they count towards the players
    // on each version, and the checkbox only decides whether they are shown.
    pending = { rows: [], started: Date.now() };
    ws.send(lobbyListReq(0, true));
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
    if (type === LOBBY_CHAT) { onChat(p, pv); return; }
    if (type === RANKINGS) { onRankings(p, pv); return; }
    if (type === STATS) { onStats(p, pv); return; }
    if (type === ERROR) {
      // Relays from before the statistics answer STATS_REQ with an error;
      // it is sent only when nothing else is waiting, so this is its answer.
      if (stats.pending && !chat.pending && !rank.pending && !pending) { stats.pending = 0; stats.unsupported = true; return; }
      if (chat.pending) { onChatError(p.length >= 2 ? pv.getUint16(0) : 0); return; }
      if (rank.pending) { onRankingsError(); return; }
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
    // Watcher counts follow the entries (relays from before them send none).
    var wat = 8 + count * ENTRY;
    var hasWatchers = p.length >= wat + count;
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
        playing: (p[o + 111] & FLAG_IN_PROGRESS) !== 0,
        note: cstr(p, o + 112, NOTE_LEN),
        watchers: hasWatchers ? p[wat + i] : 0
      });
    }
    var next = offset + count;
    if (count > 0 && next < total && pending.rows.length < MAX_ROWS) {
      ws.send(lobbyListReq(next, true));
      return;
    }
    matches = pending.rows;
    pending = null;
    lobbyUnsupported = false;
    listedAt = Date.now();
    render();
  }

  function statusText(m) {
    if (!m.playing) return 'Waiting ' + ageText(m.age);
    return 'Being played' + (m.watchers ? ' · ' + m.watchers + ' watching' : '');
  }

  // ---- how matches connect (punch statistics) ------------------------------

  var stats = { pending: 0, timer: null, unsupported: false };

  // A new relay never answers a STATS_REQ it refuses, so stop waiting soon.
  function statsBusy() { return !!(stats.pending && Date.now() - stats.pending < 1500); }

  function statsRefresh() {
    clearTimeout(stats.timer);
    if (!ws || ws.readyState !== WebSocket.OPEN || stats.unsupported) return;
    // Alone on the wire, like the other requests, so an old relay's error is not mistaken.
    if (pending || chatBusy() || rankBusy() || statsBusy()) {
      stats.timer = setTimeout(statsRefresh, 1000);
      return;
    }
    stats.timer = setTimeout(statsRefresh, STATS_REFRESH_MS);
    stats.pending = Date.now();
    ws.send(packet(STATS_REQ, new Uint8Array([STATS_DAYS, 0, 0, 0])));
  }

  // "Last 7 days: 12 of 15 matches connected directly (80%)." Pairs that asked for the
  // relay only (browsers) are left out: they never try a direct path.
  function onStats(p, pv) {
    stats.pending = 0;
    if (p.length < 4 || p[1] < 2 || p.length < 4 + p[1] * 8) return;
    var kinds = p[1], direct = 0, relayed = 0, relayOnly = 0;
    for (var k = 0; k < kinds; k++) {
      var d = pv.getUint32(4 + k * 4), r = pv.getUint32(4 + (kinds + k) * 4);
      if (k < 2) { direct += d; relayed += r; } else { relayOnly += d + r; }
    }
    var box = $('punchStats');
    var tried = direct + relayed;
    box.hidden = tried + relayOnly === 0;
    if (box.hidden) return;
    var text = 'Last ' + p[0] + ' days: ';
    if (tried) {
      text += direct + ' of ' + tried + (tried === 1 ? ' match' : ' matches') + ' between emulators connected directly (' +
        Math.round(direct * 100 / tried) + '%); the rest went through the lobby server.';
    }
    if (relayOnly) text += (tried ? ' ' : '') + relayOnly + (relayOnly === 1 ? ' match' : ' matches') + ' with a browser player went through the lobby server.';
    box.textContent = text;
  }

  function ageText(s) {
    if (s < 60) return s + 's';
    if (s < 3600) return Math.floor(s / 60) + 'm';
    return Math.floor(s / 3600) + 'h ' + Math.floor((s % 3600) / 60) + 'm';
  }

  // Emulator versions. A version ending in "+" and 8 hex digits carries a
  // compatibility key: releases with the same key play each other. Others
  // (older emulators) only play the very same version.
  function verKey(v) {
    var m = /\+([0-9A-Fa-f]{8})$/.exec(v || '');
    return m ? m[1].toUpperCase() : '';
  }
  function verRelease(v) { return verKey(v) ? v.slice(0, -9) : (v || ''); }
  function verGroup(v) { return verKey(v) ? 'key:' + verKey(v) : (v || 'unknown'); }
  function verCompatible(a, b) { return !!a && !!b && verGroup(a) === verGroup(b); }
  // Groups of compatible versions, with the release names seen in each.
  function versionGroups() {
    var groups = {};
    function add(v) {
      if (!v) return;
      var g = groups[verGroup(v)] || (groups[verGroup(v)] = { id: verGroup(v), names: [] });
      if (g.names.indexOf(verRelease(v)) < 0) g.names.push(verRelease(v));
    }
    matches.forEach(function (m) { add(m.version); });
    add(emu.netVersion);
    Object.keys(groups).forEach(function (k) { groups[k].names.sort().reverse(); });
    return groups;
  }
  function groupLabel(g) { return g.names.join(' / ') || 'unknown'; }

  function render() {
    var versionSel = $('filterVersion');
    var chosen = versionSel.value;
    var groups = versionGroups();
    if (chosen && !groups[chosen]) groups[chosen] = { id: chosen, names: [chosen.replace(/^key:/, '')] };
    versionSel.textContent = '';
    versionSel.appendChild(new Option('All versions', ''));
    Object.keys(groups).sort(function (a, b) {
      return groupLabel(groups[b]).localeCompare(groupLabel(groups[a]));
    }).forEach(function (k) {
      var mine = emu.netVersion && verGroup(emu.netVersion) === k;
      versionSel.appendChild(new Option(groupLabel(groups[k]) + (mine ? ' (browser emulator)' : ''), k));
    });
    versionSel.value = chosen;

    renderCounts();
    updateChatMatches();
    rankGames();
    var text = $('filterText').value.trim().toLowerCase();
    var showPlaying = $('showPlaying').checked;
    var listed = matches.filter(function (m) { return showPlaying || !m.playing; });
    var shown = listed.filter(function (m) {
      if (chosen && verGroup(m.version) !== chosen) return false;
      if (text && (m.title + ' ' + m.host + ' ' + m.code + ' ' + m.note).toLowerCase().indexOf(text) < 0) return false;
      return true;
    });
    var waiting = shown.filter(function (m) { return !m.playing; }).length;

    // Rebuild the rows only when the matches change, so buttons do not move
    // under the pointer on every refresh; otherwise just update the ages.
    var key = JSON.stringify([emu.ready, emu.netVersion, inviteCode, shown.map(function (m) {
      return [m.code, m.title, m.host, m.version, m.crc, m.playing, m.note];
    })]);
    if (key === renderedKey) {
      shown.forEach(function (m, i) {
        if (statusCells[i]) statusCells[i].textContent = statusText(m);
      });
    } else {
      renderedKey = key;
      buildRows(shown);
    }
    $('matchTable').hidden = shown.length === 0;
    if (lobbyUnsupported) return;
    var updated = ' Updated ' + new Date(listedAt).toLocaleTimeString() + '.';
    if (inviteCode && !matches.some(function (m) { return m.code === inviteCode; })) {
      setMessage('The match ' + inviteCode + ' from your invite link is not open any more: the host left or it ' +
        'already started.' + updated);
    } else if (listed.length === 0) {
      setMessage((crcFilter ? 'No matches for this game are waiting. Host one and it shows up here.'
        : 'No matches are waiting. Host one from CUzeboxEX or below and it shows up here.') + updated);
    } else {
      setMessage(waiting + (waiting === 1 ? ' match is' : ' matches are') + ' waiting' +
        (shown.length < listed.length ? ' (' + (listed.length - shown.length) + ' hidden by filters)' : '') +
        '.' + updated);
    }
  }

  // Players per group of compatible emulator versions: one for a waiting
  // match, two once it is being played. Other groups cannot be matched with you.
  function renderCounts() {
    var byVersion = {};
    var groups = versionGroups();
    matches.forEach(function (m) {
      var g = verGroup(m.version);
      var v = byVersion[g] || (byVersion[g] = { waiting: 0, playing: 0 });
      if (m.playing) v.playing += Math.max(2, m.members); else v.waiting += 1;
    });
    var box = $('versionCounts');
    box.textContent = '';
    var versions = Object.keys(byVersion).sort(function (a, b) {
      return groupLabel(groups[b]).localeCompare(groupLabel(groups[a]));
    });
    box.hidden = versions.length === 0;
    if (!versions.length) return;
    box.appendChild(document.createTextNode('Players in the lobby: '));
    versions.forEach(function (v, i) {
      var c = byVersion[v];
      var b = document.createElement('b');
      b.textContent = groupLabel(groups[v]) + (emu.netVersion && verGroup(emu.netVersion) === v ? ' (browser)' : '');
      if (i) box.appendChild(document.createTextNode(' · '));
      box.appendChild(b);
      box.appendChild(document.createTextNode(' ' + c.waiting + ' waiting' + (c.playing ? ', ' + c.playing + ' playing' : '')));
    });
  }

  function inviteLink(code) {
    return location.origin + location.pathname + '?code=' + encodeURIComponent(code);
  }

  function copyButton(label, text, done) {
    var b = document.createElement('button');
    b.type = 'button';
    b.className = 'btn';
    b.textContent = label;
    b.onclick = function () {
      (navigator.clipboard ? navigator.clipboard.writeText(text) : Promise.reject())
        .then(function () { b.textContent = done; }, function () { window.prompt('Copy this:', text); });
    };
    return b;
  }

  var renderedKey = '';
  var statusCells = [];
  var inviteCode = (params.get('code') || '').trim().toUpperCase().replace(/[^A-Z0-9]/g, '').slice(0, 7);

  function buildRows(shown) {
    var rows = $('matchRows');
    rows.textContent = '';
    statusCells = [];
    shown.forEach(function (m) {
      var tr = document.createElement('tr');
      tr.className = (m.playing ? 'playing' : '') + (m.code === inviteCode ? ' invited' : '');
      function cell(t, cls) {
        var td = document.createElement('td');
        td.textContent = t;
        if (cls) td.className = cls;
        tr.appendChild(td);
        return td;
      }
      var game = cell(m.title || 'Unknown game');
      game.title = 'ROM CRC ' + hex8(m.crc);
      if (m.note) {
        var note = document.createElement('div');
        note.className = 'note';
        note.textContent = m.note;
        game.appendChild(note);
      }
      cell(m.host || '—');
      var ver = cell(verRelease(m.version) || 'unknown');
      if (verKey(m.version)) ver.title = 'Plays with every version whose key is ' + verKey(m.version);
      statusCells.push(cell(statusText(m)));
      cell(m.code, 'code');
      var actions = cell('', 'actions');
      if (!m.playing) {
        actions.appendChild(copyButton('Copy code', m.code, 'Copied'));
        actions.appendChild(document.createTextNode(' '));
        actions.appendChild(copyButton('Copy invite link', inviteLink(m.code), 'Link copied'));
        if (emu.ready && verCompatible(m.version, emu.netVersion)) {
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

  // ---- rankings ----------------------------------------------------------
  // RANKINGS_REQ / RANKINGS: the lobby's leaderboard, of one game (its ROM
  // CRC) or of all games. Games that tell the emulator who won count wins
  // and losses; every lobby match counts as played. Names are not accounts.

  var rank = { crc: crcFilter, offset: 0, total: 0, pending: null, timer: null, titles: {}, off: false };

  function rankBusy() { return !!(rank.pending && Date.now() - rank.pending.started < 4000); }

  function rankingsReq(crc, offset) {
    // Padded: the lobby answers with no more than it is sent.
    var p = new Uint8Array(8 + RANK_PAGE * RANK_ENTRY);
    var dv = new DataView(p.buffer);
    dv.setUint32(0, crc >>> 0);
    dv.setUint16(4, offset);
    p[6] = RANK_PAGE;
    return packet(RANKINGS_REQ, p);
  }

  function rankRefresh() {
    clearTimeout(rank.timer);
    if (rank.off || !ws || ws.readyState !== WebSocket.OPEN) return;
    if (chatBusy() || rankBusy() || statsBusy() || (pending && Date.now() - pending.started < 4000)) {
      rank.timer = setTimeout(rankRefresh, 300);
      return;
    }
    rank.timer = setTimeout(rankRefresh, document.hidden ? RANK_REFRESH_MS * 4 : RANK_REFRESH_MS);
    rank.pending = { started: Date.now(), crc: rank.crc, offset: rank.offset };
    ws.send(rankingsReq(rank.crc, rank.offset));
  }

  function onRankingsError() {
    rank.pending = null;
    rank.off = true;
    $('rankStatus').textContent = 'This server\'s lobby does not keep rankings yet.';
    $('rankTable').hidden = true;
  }

  function onRankings(p, pv) {
    var asked = rank.pending;
    rank.pending = null;
    if (!asked || p.length < 8) return;
    var total = pv.getUint16(0);
    var offset = pv.getUint16(2);
    var count = p[4];
    var body = $('rankRows');
    body.textContent = '';
    for (var i = 0; i < count && 8 + (i + 1) * RANK_ENTRY <= p.length; i++) {
      var o = 8 + i * RANK_ENTRY;
      var tr = document.createElement('tr');
      [String(offset + i + 1), cstr(p, o, NAME_LEN), pv.getUint32(o + 20), pv.getUint32(o + 24), pv.getUint32(o + 28),
        pv.getUint32(o + 16)].forEach(function (v, k) {
        var td = document.createElement('td');
        td.textContent = v;
        if (k !== 1) td.className = 'num';
        tr.appendChild(td);
      });
      body.appendChild(tr);
    }
    rank.total = total;
    $('rankTable').hidden = count === 0;
    $('rankPrev').disabled = offset === 0;
    $('rankNext').disabled = offset + count >= total;
    $('rankStatus').textContent = total === 0 ? 'Nobody is ranked for this yet. Play a lobby match!'
      : total + (total === 1 ? ' player' : ' players') + ' ranked. Updated ' + new Date().toLocaleTimeString() + '.';
  }

  // Games seen in the lobby can be picked; their titles come from the matches.
  function rankGames() {
    var sel = $('rankGame');
    var chosen = sel.value;
    matches.forEach(function (m) { if (m.crc && m.title) rank.titles[hex8(m.crc)] = m.title; });
    if (crcFilter && !rank.titles[hex8(crcFilter)]) rank.titles[hex8(crcFilter)] = 'This game (' + hex8(crcFilter) + ')';
    var key = Object.keys(rank.titles).sort().join();
    if (key === sel.dataset.key) return;
    sel.dataset.key = key;
    sel.textContent = '';
    sel.appendChild(new Option('All games', '0'));
    Object.keys(rank.titles).sort(function (a, b) { return rank.titles[a].localeCompare(rank.titles[b]); }).forEach(function (c) {
      sel.appendChild(new Option(rank.titles[c], c));
    });
    sel.value = sel.dataset.init ? chosen : (rank.crc ? hex8(rank.crc) : '0');
    sel.dataset.init = '1';
  }

  function rankPick(crc, offset) {
    rank.crc = crc >>> 0;
    rank.offset = Math.max(0, offset);
    rank.off = false;
    rankRefresh();
  }

  // ---- lobby chat --------------------------------------------------------
  // One public channel per relay (LOBBY_CHAT_REQ / LOBBY_CHAT): each request
  // fetches the messages after the last one shown and may post one. The
  // relay adds its own lines: "<host> is hosting ... - room CODE" (MATCH) and
  // "<name> wants to play <title>" (WANTED, from Ask for a game).

  var chat = { after: 0, pending: null, timer: null, off: false, lines: 0, queue: [], matchLines: [],
    wantedLines: [], asked: {}, unread: 0, loadedOnce: false };

  function chatBusy() { return !!(chat.pending && Date.now() - chat.pending.started < 4000); }

  function chatReq(after, name, text, flags) {
    var p = new Uint8Array(4 + NAME_LEN + CHAT_TEXT_LEN + 4);
    new DataView(p.buffer).setUint32(0, after >>> 0);
    function put(off, len, s) {
      for (var i = 0; i < s.length && i < len - 1; i++) p[off + i] = s.charCodeAt(i) & 0x7f;
    }
    put(4, NAME_LEN, name || '');
    put(4 + NAME_LEN, CHAT_TEXT_LEN, text || '');
    p[4 + NAME_LEN + CHAT_TEXT_LEN] = flags || 0;
    return packet(CHAT_REQ, p);
  }

  function cleanText(s, max) { return s.replace(/[^\x20-\x7e]/g, '').trim().slice(0, max); }

  function chatName() { return cleanText($('chatName').value, 12) || ($('playerName') && cleanText($('playerName').value, 12)) || ''; }

  // Sends the next post if one is waiting, else a fetch; one request at a time.
  function chatPoll() {
    clearTimeout(chat.timer);
    chat.timer = setTimeout(chatPoll, document.hidden ? CHAT_POLL_HIDDEN_MS : CHAT_POLL_MS);
    if (chat.off || !ws || ws.readyState !== WebSocket.OPEN || chatBusy()) return;
    if ((pending && Date.now() - pending.started < 4000) || rankBusy() || statsBusy()) { clearTimeout(chat.timer); chat.timer = setTimeout(chatPoll, 250); return; }
    var post = chat.queue.length ? chat.queue[0] : null;
    chat.pending = { started: Date.now(), post: post };
    ws.send(chatReq(chat.after, chatName(), post ? post.text : '', post && post.wanted ? CHAT_FLAG_WANTED : 0));
  }

  function chatStatus(t) { $('chatStatus').textContent = t; }

  function onChat(p, pv) {
    var sent = chat.pending && chat.pending.post;
    chat.pending = null;
    if (p.length < 8) return;
    if (sent) {
      chat.queue.shift();
      chatStatus(sent.wanted ? 'Asked for ' + sent.text + '. You will hear when someone hosts it.' : '');
      if (sent.wanted) chat.asked[sent.text.toLowerCase()] = Date.now();
    }
    var latest = pv.getUint32(0);
    var count = p[4];
    var log = $('chatLog');
    log.classList.add('loaded');   // an empty log now means no messages, not "still loading"
    var atBottom = log.scrollTop + log.clientHeight >= log.scrollHeight - 4;
    var last = chat.after;
    if (latest < chat.after) last = 0;   // the relay restarted: its ids start over
    for (var i = 0; i < count && 8 + (i + 1) * CHAT_ENTRY <= p.length; i++) {
      var o = 8 + i * CHAT_ENTRY;
      var id = pv.getUint32(o);
      if (id <= last) continue;
      last = id;
      addChatLine(pv.getUint16(o + 4), cstr(p, o + 8, NAME_LEN), cstr(p, o + 8 + NAME_LEN, CHAT_TEXT_LEN), p[o + 6]);
    }
    chat.after = count ? last : latest;
    chat.loadedOnce = true;
    if (atBottom) log.scrollTop = log.scrollHeight;
    // A match was just announced: list it now rather than at the next refresh.
    if (chat.newMatch) { chat.newMatch = false; refresh(); }
    // More waiting (a page of 8 came back), or a post queued: ask again now.
    if ((count === 8 && last < latest) || chat.queue.length) chatPoll();
  }

  function addChatLine(ageS, name, text, flags) {
    var log = $('chatLog');
    var line = document.createElement('div');
    var at = Date.now() - ageS * 1000;
    var match = (flags & CHAT_FLAG_MATCH) ? /room ([A-Z0-9]+)$/.exec(text) : null;
    var wanted = (flags & CHAT_FLAG_WANTED) ? /^wants to play (.+)$/.exec(text) : null;
    var mine = (name || 'Player') === (chatName() || 'Player');
    line.className = 'msg' + (match ? ' matchPost' : '') + (wanted ? ' wantedPost' : '');
    var time = document.createElement('span');
    time.className = 'time';
    time.textContent = new Date(at).toLocaleTimeString([], { hour: '2-digit', minute: '2-digit' });
    var who = document.createElement('span');
    who.className = 'who';
    // The relay's own lines read "<name> is hosting ..." / "<name> wants to play ...".
    who.textContent = (name || 'Player') + (match || wanted ? '' : ':');
    line.appendChild(time);
    line.appendChild(who);
    line.appendChild(document.createTextNode(text));
    var act = document.createElement('span');
    act.className = 'matchAction';
    line.appendChild(act);
    if (match) {
      var ml = { code: match[1], at: at, el: line, act: act, state: '',
        title: text.replace(/^is hosting /, '').split(' - ')[0], fresh: chat.loadedOnce && ageS < 60 };
      chat.matchLines.push(ml);
      chat.newMatch = true;
      updateChatMatches();
    }
    if (wanted && !mine) {
      chat.wantedLines.push({ title: wanted[1], el: line, act: act, state: '' });
      updateWantedLines();
    }
    log.appendChild(line);
    // Lines that came in while this tab was in the background.
    if (chat.loadedOnce && !mine && document.hidden) { chat.unread++; showUnread(); }
    if (++chat.lines > CHAT_MAX_LINES) {
      var gone = log.firstChild;
      chat.matchLines = chat.matchLines.filter(function (m) { return m.el !== gone; });
      chat.wantedLines = chat.wantedLines.filter(function (m) { return m.el !== gone; });
      log.removeChild(gone);
      chat.lines--;
    }
  }

  // ---- alerts --------------------------------------------------------------

  var baseTitle = document.title;
  var audio = null;

  function showUnread() {
    document.title = (chat.unread ? '(' + chat.unread + ') ' : '') + baseTitle;
  }

  // A short two-note chime. Browsers only allow sound after the player has
  // clicked or typed on the page, so the first alerts may be silent.
  function chime() {
    try {
      audio = audio || new (window.AudioContext || window.webkitAudioContext)();
      if (audio.state === 'suspended') audio.resume();
      [660, 880].forEach(function (f, i) {
        var o = audio.createOscillator();
        var g = audio.createGain();
        var t = audio.currentTime + i * 0.15;
        o.frequency.value = f;
        g.gain.setValueAtTime(0.0001, t);
        g.gain.exponentialRampToValueAtTime(0.15, t + 0.02);
        g.gain.exponentialRampToValueAtTime(0.0001, t + 0.14);
        o.connect(g);
        g.connect(audio.destination);
        o.start(t);
        o.stop(t + 0.15);
      });
    } catch (e) { /* no audio */ }
  }

  function alertPlayer(text) {
    chatStatus(text);
    chime();
    if (document.hidden) { chat.unread++; showUnread(); }
  }

  document.addEventListener('pointerdown', function () { if (audio && audio.state === 'suspended') audio.resume(); });

  // ---- match and request lines -------------------------------------------

  // Why the browser player cannot join m, or '' when it can.
  function joinProblem(m) {
    if (!emu.ready) return '';
    if (!verCompatible(m.version, emu.netVersion)) {
      return 'needs CUzeboxEX ' + (verRelease(m.version) || 'of the same version') +
        (verKey(m.version) ? ' or a compatible version' : '');
    }
    if (emu.romLoaded && emu.crc === m.crc) return '';
    if (libraryGameFor(m)) return '';
    return 'game not in the library: load your copy of ' + (m.title || 'it') + ' first';
  }

  // Match lines offer to join while their match is waiting, say why not when
  // the browser cannot, and say so once a later list shows it has gone
  // (started, or the host left).
  function updateChatMatches() {
    chat.matchLines.forEach(function (ml) {
      var m = matches.filter(function (x) { return x.code === ml.code; })[0];
      var problem = m && !m.playing ? joinProblem(m) : '';
      var state = m ? (m.playing ? 'playing' : (!emu.ready ? 'open' : (problem ? 'cannot:' + problem : 'join')))
        : (listedAt > ml.at + 1000 ? 'gone' : '');
      // Someone hosted a game this player asked for.
      var asked = chat.asked[(m && m.title || ml.title).toLowerCase()];
      if (ml.fresh && asked && ml.at > asked && state && state !== 'gone' && state !== 'playing') {
        ml.fresh = false;
        alertPlayer((m && m.host || 'Someone') + ' is hosting ' + (m && m.title || ml.title) + ', which you asked for.');
      }
      if (state === ml.state) return;
      ml.state = state;
      ml.act.textContent = '';
      ml.el.classList.toggle('gone', state === 'gone' || state === 'playing');
      if (state === 'join') {
        var b = document.createElement('button');
        b.type = 'button';
        b.className = 'btn small';
        b.textContent = 'Join in browser';
        b.onclick = function () { $('joinCode').value = m.code; joinMatch(m); };
        ml.act.appendChild(b);
      } else if (state === 'open' || state.indexOf('cannot:') === 0) {
        if (state !== 'open') {
          var why = document.createElement('span');
          why.className = 'why';
          why.textContent = '(' + state.slice(7) + ') ';
          ml.act.appendChild(why);
        }
        ml.act.appendChild(copyButton('Copy code', ml.code, 'Copied'));
      } else if (state) {
        ml.act.textContent = state === 'playing' ? '(being played)' : '(closed)';
      }
    });
  }

  function libraryGameTitled(title) {
    var want = (title || '').toLowerCase();
    return library.filter(function (g) { return stem(g.file_name) === want || (g.title || '').toLowerCase() === want; })[0] || null;
  }

  // Someone asked for a game: offer to host it when the browser can.
  function updateWantedLines() {
    chat.wantedLines.forEach(function (wl) {
      var loaded = emu.romLoaded && romTitle().toLowerCase() === wl.title.toLowerCase();
      var state = !emu.ready || emu.role ? '' : (loaded ? 'host' : (libraryGameTitled(wl.title) ? 'load' : ''));
      if (state === wl.state) return;
      wl.state = state;
      wl.act.textContent = '';
      if (!state) return;
      var b = document.createElement('button');
      b.type = 'button';
      b.className = 'btn small';
      b.textContent = 'Host it in browser';
      b.onclick = async function () {
        if (!(emu.romLoaded && romTitle().toLowerCase() === wl.title.toLowerCase())) {
          if (!await loadLibraryGame(libraryGameTitled(wl.title))) return;
        }
        hostMatch();
      };
      wl.act.appendChild(b);
    });
  }

  function onChatError(code) {
    var sent = chat.pending && chat.pending.post;
    chat.pending = null;
    if (code === ERR_CHAT_LIMIT) {
      if (sent && sent.wanted) {
        chat.queue.shift();
        chatStatus('You can ask for a game once a minute.');
        return;
      }
      chatStatus('You are sending messages too fast. Yours is sent in a few seconds.');
      clearTimeout(chat.timer);
      chat.timer = setTimeout(chatPoll, 3000);
      return;
    }
    if (code === ERR_CHAT_OFF || code === ERR_UNSUPPORTED) {
      chat.off = true;
      chat.queue = [];
      $('chatForm').hidden = true;
      chatStatus(code === ERR_CHAT_OFF ? 'Chat is turned off on this server.'
        : 'This server\'s relay does not have lobby chat yet.');
      return;
    }
    if (sent) chat.queue.shift();
    if (code === ERR_NAME_TAKEN) {
      chatStatus('Someone else in the lobby is using the name ' + (chatName() || 'you chose') + '. Pick another name.');
      $('chatName').focus();
    } else if (code === ERR_CHAT_REFUSED) {
      chatStatus('The server refused that message.');
    } else {
      chatStatus('The server refused that message (error ' + code + ').');
    }
  }

  function queuePost(post) {
    if (chat.off) return false;
    if (chat.queue.length >= 3) { chatStatus('Wait for your last messages to go through.'); return false; }
    chat.queue.push(post);
    chatPoll();
    return true;
  }

  $('chatForm').onsubmit = function (ev) {
    ev.preventDefault();
    var text = cleanText($('chatText').value, CHAT_TEXT_LEN - 1);
    if (text && queuePost({ text: text })) $('chatText').value = '';
  };
  // Ask for a game: the one loaded in the browser player, else the one
  // picked in the game library.
  $('chatAsk').onclick = function () {
    var title = '';
    if (emu.romLoaded) title = romTitle();
    else if (library.length) {
      var g = library.filter(function (x) { return String(x.id) === $('libraryGame').value; })[0];
      title = g ? g.title : '';
    }
    title = cleanText(title, 47);
    if (!title) { chatStatus('Pick a game in the library below (or load one) first, then ask for it.'); return; }
    queuePost({ text: title, wanted: true });
  };
  $('chatName').onchange = function () {
    var name = cleanText($('chatName').value, 12);
    $('chatName').value = name;
    if ($('playerName')) $('playerName').value = name;
    try { localStorage.setItem('emuLobbyName', name); } catch (e) { /* storage blocked */ }
  };
  try { $('chatName').value = localStorage.getItem('emuLobbyName') || ''; } catch (e) { /* storage blocked */ }
  document.addEventListener('visibilitychange', function () {
    if (document.hidden) return;
    chat.unread = 0;
    showUnread();
    chatPoll();
  });

  $('refresh').onclick = function () { pending = null; refresh(); };
  $('rankGame').onchange = function () { rankPick(parseInt($('rankGame').value, 16) || 0, 0); };
  $('rankPrev').onclick = function () { rankPick(rank.crc, rank.offset - RANK_PAGE); };
  $('rankNext').onclick = function () { rankPick(rank.crc, rank.offset + RANK_PAGE); };
  $('showPlaying').onchange = render;
  $('filterText').oninput = render;
  $('filterVersion').onchange = render;

  // ---- browser emulator --------------------------------------------------

  // version: the release (emulator.json); netVersion: what it sends to the
  // lobby and peers, read from the emulator once it runs.
  var emu = { ready: false, version: '', netVersion: '', romLoaded: false, crc: 0, role: '', peerName: '', poll: null, loading: false };
  var buttons = ['romFile', 'libraryGame', 'loadLibrary', 'hostMatch', 'joinMatch', 'readyMatch', 'startMatch', 'leaveMatch'];
  var library = [];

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
    $('chatName').value = name;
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
    if (replay.meta && !replay.started && emu.crc === replay.crc && Module._mainui_match_replay_play) playReplay();
  }

  // ---- a shared match replay (?replay=<id>) ------------------------------
  // CUzeboxEX uploads a match replay to /api/replays and gets a link here.
  // The page loads the replay's game (from the library by its CRC, or the
  // player's own copy) and plays the replay in the browser emulator.

  var replayId = (params.get('replay') || '').trim().toLowerCase();
  if (!/^[a-z0-9]{10}$/.test(replayId)) replayId = '';
  var replay = { meta: null, crc: 0, started: false, poll: null, bytes: null };

  async function fetchReplayMeta() {
    $('replayRow').hidden = false;
    $('replayDownload').hidden = true;
    try {
      var r = await fetch('/api/replays/' + replayId, { cache: 'no-store' });
      if (!r.ok) throw new Error(r.status === 404 ? 'This shared replay is not here any more (replays expire after 90 days).' : 'Could not fetch the shared replay.');
      replay.meta = await r.json();
    } catch (e) {
      $('replayInfo').textContent = e.message;
      return;
    }
    var m = replay.meta;
    replay.crc = parseInt(m.rom_crc, 16) >>> 0;
    var when = m.started_at ? ' · ' + new Date(m.started_at * 1000).toLocaleDateString() : '';
    $('replayInfo').textContent = 'Shared replay: ' + (m.players || []).join(' vs ') + ' · ' +
      (m.rom_name || 'game ' + m.rom_crc).replace(/\.(uze|hex)$/i, '') + ' · CUzeboxEX ' + verRelease(m.emu_version) + when;
    $('replayDownload').href = '/api/replays/' + replayId + '/file';
    $('replayDownload').hidden = false;
  }

  // Once the emulator runs and the library is listed: load the game, then play.
  async function prepareReplay() {
    var m = replay.meta;
    if (!m) return;
    if (!Module._mainui_match_replay_play) {
      replay.meta = null;
      emuStatus('This browser emulator is too old to play replays. Download the replay and watch it in CUzeboxEX.');
      updateReplayButtons();
      return;
    }
    if (!verCompatible(m.emu_version, emu.netVersion)) {
      emuStatus('This replay was recorded with CUzeboxEX ' + verRelease(m.emu_version) + ', which this browser emulator (' +
        verRelease(emu.netVersion) + ') cannot play. Download it and watch it in that CUzeboxEX version.');
      return;
    }
    if (emu.romLoaded && emu.crc === replay.crc) { if (!replay.started) playReplay(); return; }
    var game = library.filter(function (g) { return (g.rom_crc || '').toUpperCase() === m.rom_crc; })[0];
    if (game && await loadLibraryGame(game)) return;   // loadRom starts the replay
    emuStatus('Load your copy of ' + (m.rom_name || 'the game') + ' (CRC ' + m.rom_crc + ') to watch the replay.');
  }

  async function playReplay() {
    if (!replay.meta || emu.role || replay.busy) return;
    replay.busy = true;
    try {
      if (!replay.bytes) {
        emuStatus('Downloading the replay…');
        var r = await fetch('/api/replays/' + replayId + '/file');
        if (!r.ok) throw new Error('Could not download the replay.');
        replay.bytes = new Uint8Array(await r.arrayBuffer());
      }
      try { Module.FS.mkdir('/user/replays'); } catch (e) { /* already there */ }
      var path = '/user/replays/' + replayId + '.cmr';
      Module.FS.writeFile(path, replay.bytes);
      var ok = call('mainui_match_replay_play', 'number', ['string'], [path]);
      emuStatus(call('mainui_match_replay_status', 'string') || (ok ? 'Playing the replay.' : 'Could not play the replay.'));
      if (!ok) return;
      replay.started = true;
      $('replayPlay').textContent = 'Watch again';
      clearInterval(replay.poll);
      replay.poll = setInterval(function () {
        emuStatus(call('mainui_match_replay_status', 'string') || '');
        if (!call('mainui_match_replay_active', 'number')) { clearInterval(replay.poll); replay.poll = null; }
        updateReplayButtons();
      }, 500);
      Module.canvas.focus({ preventScroll: true });
    } catch (e) {
      emuStatus(e.message);
    } finally {
      replay.busy = false;
    }
    updateReplayButtons();
  }

  function updateReplayButtons() {
    var active = emu.ready && replay.started && !!Module._mainui_match_replay_active && !!call('mainui_match_replay_active', 'number');
    $('replayPlay').disabled = !emu.ready || !replay.meta || !!emu.role || !emu.romLoaded || emu.crc !== replay.crc;
    $('replayStop').disabled = !active;
  }

  function romTitle() {
    var name = call('mainui_get_current_rom_name', 'string') || 'Uzebox game';
    return name.replace(/^.*[\\/]/, '').replace(/\.(uze|hex)$/i, '');
  }

  // ---- game library (the same catalog as /try/) --------------------------

  var MAX_ROM_BYTES = 128 * 1024 * 1024;

  function stem(name) { return (name || '').replace(/^.*[\\/]/, '').replace(/\.(uze|hex)$/i, '').toLowerCase(); }

  async function loadLibraryList() {
    var note = $('libraryStatus');
    try {
      var r = await fetch('/api/roms', { cache: 'no-store', credentials: 'same-origin' });
      if (r.status === 401 || r.status === 403) throw new Error('Sign in to pick from the game library, or load your own ROM.');
      if (!r.ok) throw new Error('The game library is unavailable. You can still load your own ROM.');
      var data = await r.json();
      library = (data.roms || []).filter(function (g) {
        return /\.(uze|hex)$/i.test(g.file_name) && Number.isSafeInteger(g.file_size) && g.file_size > 0 &&
          g.file_size <= MAX_ROM_BYTES && Number.isSafeInteger(g.id) && /^[0-9a-f]{64}$/.test(g.sha256);
      });
      var sel = $('libraryGame');
      sel.textContent = '';
      library.forEach(function (g) {
        sel.appendChild(new Option(g.title + ' — ' + (g.version || 'build ' + g.build), String(g.id)));
      });
      note.textContent = library.length ? '' : 'No games are published in the library yet. Load your own ROM.';
    } catch (e) {
      library = [];
      note.textContent = e.message;
    }
    updateButtons(emu.role ? status() : null);
  }

  async function loadLibraryGame(game) {
    if (!game || emu.loading) return false;
    emu.loading = true;
    updateButtons(null);
    try {
      emuStatus('Downloading ' + game.title + '…');
      var r = await fetch('/api/roms/' + game.id + '/download', { credentials: 'same-origin' });
      if (!r.ok) throw new Error('Could not download ' + game.title + '. Sign in and try again.');
      var bytes = new Uint8Array(await r.arrayBuffer());
      if (bytes.length !== game.file_size) throw new Error('The download of ' + game.title + ' was incomplete.');
      var hash = Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256', bytes)), function (b) {
        return ('0' + b.toString(16)).slice(-2);
      }).join('');
      if (hash !== game.sha256) throw new Error('The download of ' + game.title + ' failed its check.');
      if (Module.installBundledFiles) Module.installBundledFiles(bytes, '/user/roms');
      await loadRom(game.file_name, bytes);
      return emu.romLoaded;
    } catch (e) {
      emuStatus(e.message);
      return false;
    } finally {
      emu.loading = false;
      updateButtons(emu.role ? status() : null);
    }
  }

  // A library game whose file name matches the title a match was hosted with.
  function libraryGameFor(m) {
    var want = stem(m && m.title);
    if (!want) return null;
    return library.filter(function (g) { return stem(g.file_name) === want || (g.title || '').toLowerCase() === want; })[0] || null;
  }

  function hostMatch() {
    if (!emu.romLoaded) { emuStatus('Load the game first.'); return; }
    applyName();
    var note = $('matchNote').value.trim().replace(/[^\x20-\x7e]/g, '').slice(0, NOTE_LEN - 1);
    if (!call('netplay_web_host', 'number', ['string', 'string', 'string'], [lobbyHostName(), romTitle(), note])) {
      emuStatus('Could not open a match.');
      return;
    }
    emu.role = 'host';
    emuStatus('Opening a match…');
    startPolling();
  }

  async function joinMatch(m) {
    var code = $('joinCode').value.trim().toUpperCase();
    if (!code) { emuStatus('Type the room code from the list or from the host.'); return; }
    // Fetch the match's game from the library when it is there and nothing,
    // or another game, is loaded.
    if (m && m.crc && (!emu.romLoaded || emu.crc !== m.crc)) {
      var game = libraryGameFor(m);
      if (game) await loadLibraryGame(game);
    }
    if (!emu.romLoaded) { emuStatus('Load the game first: ' + ((m && m.title) || 'the same game as the host') + '.'); return; }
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
    if (replayId) updateReplayButtons();
    var inMatch = !!emu.role;
    var busy = !emu.ready || inMatch || emu.loading;
    $('romFile').disabled = busy;
    $('libraryGame').disabled = busy || !library.length;
    $('loadLibrary').disabled = busy || !library.length;
    $('hostMatch').disabled = busy || !emu.romLoaded;
    // Joining can fetch the game from the library first.
    $('joinMatch').disabled = busy || (!emu.romLoaded && !library.length);
    $('leaveMatch').disabled = !inMatch;
    var invite = emu.role === 'host' && st && st.room_code && !st.session_started ? st.room_code : '';
    if ($('hostInvite').dataset.code !== invite) {
      $('hostInvite').dataset.code = invite;
      $('hostInvite').hidden = !invite;
      $('inviteUrl').value = invite ? inviteLink(invite) : '';
    }
    var connected = !!(st && st.connected);
    var started = !!(st && st.session_started);
    $('readyMatch').disabled = !connected || started;
    $('readyMatch').textContent = st && st.local_ready ? 'Not ready' : 'Ready';
    $('startMatch').disabled = !(connected && !started && emu.role === 'host' && st.local_ready && st.peer_ready);
    // Chat lines that depend on what is loaded or whether a match is open.
    updateChatMatches();
    updateWantedLines();
    // Someone joined the match this page is hosting.
    if (emu.role === 'host' && connected && !emu.alerted) {
      emu.alerted = true;
      alertPlayer((st.peer_name || 'A player') + ' joined your match.');
    }
    if (!connected) emu.alerted = false;
    if (!inMatch || !st) return;
    // The peer's lobby name is cleared once play starts; keep showing it.
    if (st.peer_name) emu.peerName = st.peer_name;
    var peer = emu.peerName || 'the other player';
    var text;
    if (started && st.peer_quiet_ms) {
      // Nothing from the other player: either end's connection may be down.
      text = 'Connection lost. Waiting for ' + peer + ', ' +
        Math.max(0, Math.ceil((st.rejoin_wait_ms - st.peer_quiet_ms) / 1000)) + ' s left…';
    } else if (started) {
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
    var replayMeta = replayId ? fetchReplayMeta() : null;
    if (replayId) $('browserPlay').scrollIntoView();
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
    emu.netVersion = emu.version;
    $('emuVersion').textContent = emu.version || '(unknown version)';
    try { $('playerName').value = localStorage.getItem('emuLobbyName') || ''; } catch (e) { /* storage blocked */ }
    if (inviteCode) $('joinCode').value = inviteCode;
    buttons.forEach(function (id) { $(id).disabled = true; });
    var libraryListed = loadLibraryList();

    // SDL renames the document after its window; keep this page's title.
    var pageTitle = document.title;
    new MutationObserver(function () {
      if (document.title !== pageTitle) document.title = pageTitle;
    }).observe(document.head, { childList: true, subtree: true, characterData: true });

    window.Module = {
      canvas: $('canvas'),
      // Emscripten sends every UDP socket over this WebSocket URL.
      websocket: { url: wsUrl, subprotocol: 'binary' },
      // A new release replaces these files under the same names.
      locateFile: function (p, prefix) { return prefix + p + '?v=' + encodeURIComponent(emu.version); },
      print: console.log,
      printErr: console.error,
      onAbort: function (what) { emuStatus('Emulator error: ' + what); },
      onRuntimeInitialized: function () {
        emu.ready = true;
        var st0 = status();
        if (st0 && st0.netplay_version) emu.netVersion = st0.netplay_version;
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
        if (replayMeta) Promise.all([replayMeta, libraryListed]).then(prepareReplay);
      }
    };
    var s = document.createElement('script');
    s.src = manifest.script + '?v=' + encodeURIComponent(emu.version);
    s.async = true;
    s.onerror = function () { emuStatus('Could not load the emulator.'); };
    document.body.appendChild(s);
  }

  $('romFile').onchange = async function (e) {
    var f = e.target.files[0];
    if (f) await loadRom(f.name, new Uint8Array(await f.arrayBuffer()));
  };
  $('loadLibrary').onclick = function () {
    var id = $('libraryGame').value;
    loadLibraryGame(library.filter(function (g) { return String(g.id) === id; })[0]);
  };
  $('copyInvite').onclick = function () {
    var url = $('inviteUrl').value;
    (navigator.clipboard ? navigator.clipboard.writeText(url) : Promise.reject())
      .then(function () { $('copyInvite').textContent = 'Link copied'; },
        function () { $('inviteUrl').select(); });
  };
  if (inviteCode) {
    $('inviteHint').hidden = false;
    $('inviteHintCode').textContent = inviteCode;
  }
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
  $('replayPlay').onclick = playReplay;
  $('replayStop').onclick = function () {
    call('mainui_match_replay_stop', null);
    emuStatus(call('mainui_match_replay_status', 'string') || 'Stopped the replay.');
    updateReplayButtons();
  };
  $('canvas').addEventListener('pointerdown', function () { Module.canvas.focus({ preventScroll: true }); });
  window.addEventListener('pagehide', function () { if (emu.role) call('netplay_web_leave', null); });

  connect();
  setupEmulator();
})();
