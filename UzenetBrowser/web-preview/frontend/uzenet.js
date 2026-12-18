/* GPL-3.0-or-later. Account or temporary guest UART for UZWEB001 only. */
(() => {
  'use strict';
  const button = document.getElementById('online');
  const guestButton = document.getElementById('guestOnline');
  const status = document.getElementById('networkStatus');
  const protocol = 'uzeweb-v1';
  const metrics = {sent:0, received:0};
  Module.uzenetMetrics = metrics;
  let socket = null, connected = false, pending = [], received = [], offset = 0;
  function disconnect(message) {
    connected = false; pending = []; received = []; offset = 0;
    if (Module._web_uart_connect) Module._web_uart_connect(0);
    const old = socket; socket = null;
    if (old) old.close();
    button.textContent = 'Connect browser';
    button.disabled = !Module.browserLoaded;
    guestButton.disabled = !Module.browserLoaded;
    status.textContent = message || 'Disconnected. Connect browser to try again.';
  }
  function drain() {
    while (offset < received.length && Module._web_uart_push(received[offset])) offset++;
    if (offset === received.length) { received = []; offset = 0; }
  }
  Module.uzenetByte = value => {
    if (!connected || !socket) return;
    pending.push(value);
    if (pending.length > 512) disconnect('The cartridge send queue filled. Reconnect browser.');
  };
  Module.uzenetReset = () => {
    // The ROM deliberately pulses ESP reset on a timed reconnect. Keep the
    // authenticated bridge connection and start its transparent UART afresh.
    if (connected && socket) { pending = []; received = []; offset = 0; Module._web_uart_connect(1); }
  };
  setInterval(() => {
    if (!connected || !socket) return;
    drain();
    if (!pending.length) return;
    if (socket.bufferedAmount > 8192) { disconnect('The connection cannot keep up. Keep this tab visible and reconnect.'); return; }
    socket.send(new Uint8Array(pending)); metrics.sent += pending.length; pending = [];
  }, 5);
  async function connect(guest = false) {
    if (socket) { disconnect(); return; }
    if (!Module.browserLoaded) return;
    button.disabled = true;
    guestButton.disabled = true;
    try {
      let user;
      if (!guest) {
        const response = await fetch('/api/me', {credentials:'same-origin', cache:'no-store'});
        if (!response.ok) throw new Error('Sign in using Account / sign in, or choose Browse as guest.');
        user = await response.json();
        if (!['room.use','browser.use'].every(permission => (user.permissions || []).includes(permission))) throw new Error('Your account needs Room and Web browser permission. Ask an administrator to enable them.');
      }
      if (!Module._web_uart_radio || !Module._web_uart_connect || !Module._web_uart_push) throw new Error('Reload this page to update the emulator.');
      status.textContent = guest ? 'Connecting a temporary guest session…' : 'Connecting your browser session…';
      Module._web_uart_radio(1);
      const ws = new WebSocket((location.protocol === 'https:' ? 'wss://' : 'ws://') + location.host + '/browser/ws');
      socket = ws; ws.binaryType = 'arraybuffer';
      ws.onopen = () => { if (socket === ws) ws.send(JSON.stringify(guest ? {protocol, guest:true} : {protocol, csrf:user.csrf_token})); };
      ws.onmessage = event => {
        if (socket !== ws) return;
        if (typeof event.data === 'string') {
          let info;
          try { info = JSON.parse(event.data); } catch (_) { disconnect('Invalid browser session response. Reconnect.'); return; }
          if (info.status !== 'connected' || info.protocol !== protocol) { disconnect('Browser update required. Reload this page.'); return; }
          connected = true; Module._web_uart_connect(1); button.textContent = 'Disconnect'; button.disabled = false;
          status.textContent = 'Connected as ' + info.player + '. Use the controls below to browse.';
          Module.canvas.focus({preventScroll:true});
          return;
        }
        if (!connected) { disconnect('Unexpected browser data. Reconnect.'); return; }
        const bytes = new Uint8Array(event.data);
        if (received.length - offset + bytes.length > 8192) { disconnect('The cartridge cannot keep up. Keep this tab visible and reconnect.'); return; }
        if (offset) { received = received.slice(offset); offset = 0; }
        for (const byte of bytes) received.push(byte);
        metrics.received += bytes.length;
        drain();
      };
      ws.onclose = event => { if (socket === ws) disconnect((event.reason || 'The browser connection closed.') + ' Connect browser to retry.'); };
      ws.onerror = () => { if (socket === ws) status.textContent = 'Connection interrupted; waiting for the server…'; };
    } catch (error) { disconnect(error.message); }
  }
  button.addEventListener('click', () => connect(false));
  guestButton.addEventListener('click', () => connect(true));
  document.addEventListener('uzenet-rom-change', () => disconnect('Loading browser cartridge…'));
  document.addEventListener('uzeweb-rom-ready', () => {
    button.disabled = false;
    guestButton.disabled = false;
    status.textContent = 'Cartridge ready. Choose Browse as guest, or sign in and Connect browser.';
  });
  window.addEventListener('pagehide', () => disconnect());
})();
