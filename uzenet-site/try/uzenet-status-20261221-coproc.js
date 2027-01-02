/* Same-origin authenticated browser sessions. ROMs and saves remain local. */
(() => {
  const button = document.getElementById('online');
  const guest = document.getElementById('guest');
  let signedIn = false, guestsEnabled = false;
  let savedGuestToken = '';
  try { savedGuestToken = sessionStorage.getItem('uzenet-browser-guest-token') || ''; } catch (_) {}
  function setGuestStatus(text) {
    status.textContent = text + ' ';
    const a = document.createElement('a');
    a.href = '/account.html'; a.target = '_blank'; a.rel = 'noopener';
    a.textContent = 'Sign in';
    status.appendChild(a);
  }
  const authReady = Promise.all([
    fetch('/api/me', {credentials:'same-origin', cache:'no-store'}).then(r => { signedIn = r.ok; }).catch(() => { signedIn = false; }),
    fetch('/api/config', {cache:'no-store'}).then(r => r.json()).then(c => { guestsEnabled = !!c.browser_guests; }).catch(() => { guestsEnabled = false; }),
  ]).then(() => {
    // When not signed in and guests are enabled, default Connect online to guest
    // mode and keep the separate Play as guest button hidden to reduce clutter.
    guest.hidden = !guestsEnabled || !signedIn;
    if (!signedIn && guestsEnabled && !connected) {
      button.textContent = 'Connect as guest';
      setGuestStatus('Ready to connect as guest when you load a game, or');
    }
  });
  const status = document.getElementById('networkStatus');
  let socket = null, pending = [], connected = false;
  let boneRejoin = false, savedRejoin = null;
  try { savedRejoin = JSON.parse(sessionStorage.getItem('uzenet-boneshakers-rejoin') || 'null'); } catch (_) {}
  let radioRetryTimer = null, radioRetries = 0, lastGuest = false;
  let localFirmware = false;
  let radio = false, stud = false, farkle = false, holdem = false, connectFour = false, reversi = false, fujinet = false, lichess = false, unmuxTube = false, unmuxUnos = false, unmuxEmu = false, unmuxWb = false;
  let unmuxSocket = null, unmuxTxQueue = [], unmuxRxQueue = [], unmuxDrainTimer = null;
  let unmuxWsInflight = 0, unmuxWsLastAsk = 0, unmuxTubeActive = false;
  function topUpTubeCredits(force) {
    if (!unmuxTube || unmuxUnos || unmuxEmu || unmuxWb || !unmuxTubeActive) return;
    if (!unmuxSocket || unmuxSocket.readyState !== 1) return;
    const now = performance.now();
    if (unmuxWsInflight > 0 && (now - unmuxWsLastAsk) > 1500) unmuxWsInflight = 0;
    let queuedS1 = 0;
    for (let i = 0; i < unmuxRxQueue.length; i++) {
      if (unmuxRxQueue[i][0] === 1) queuedS1++;
    }
    const inPipe = queuedS1 + unmuxWsInflight;
    const need = 16 - inPipe;
    if (need <= 0) return;
    if (!force && need < 4 && inPipe >= 4) return;
    const ask = Math.min(need, 8);
    const pkt = new Uint8Array([4, 0, 1, 0x20, ask]);
    unmuxSocket.send(pkt);
    metrics.sent += pkt.length;
    unmuxWsInflight += ask;
    unmuxWsLastAsk = now;
  }
  function drainUnmuxRx() {
    if (!Module._web_umx_rx_buf || !Module._web_umx_rx_push) return;
    let pushedS1 = false;
    while (unmuxRxQueue.length) {
      const frame = unmuxRxQueue[0];
      const payload = frame.subarray(3);
      if (payload.length) HEAPU8.set(payload, Module._web_umx_rx_buf());
      if (!Module._web_umx_rx_push(frame[0], frame[1], frame[2], payload.length)) break;
      if (frame[0] === 1) pushedS1 = true;
      unmuxRxQueue.shift();
    }
    if (pushedS1) topUpTubeCredits(false);
    if (unmuxRxQueue.length && !unmuxDrainTimer) {
      unmuxDrainTimer = setTimeout(() => { unmuxDrainTimer = null; drainUnmuxRx(); }, 16);
    }
  }
  function closeUnmux(message) {
    unmuxTxQueue = []; unmuxRxQueue = [];
    unmuxWsInflight = 0; unmuxWsLastAsk = 0; unmuxTubeActive = false;
    if (unmuxDrainTimer) { clearTimeout(unmuxDrainTimer); unmuxDrainTimer = null; }
    if (Module._web_umx_set_connected) Module._web_umx_set_connected(0);
    const old = unmuxSocket; unmuxSocket = null;
    if (old) { try { old.close(); } catch (_) {} }
    if (message) status.textContent = message;
  }
  function openUnmux() {
    closeUnmux();
    const endpoint = unmuxWb ? '/whiteboard/ws' : unmuxEmu ? '/emunet/ws' : unmuxUnos ? '/unos-radio/ws' : '/tube/ws';
    const ws = new WebSocket((location.protocol === 'https:' ? 'wss://' : 'ws://') + location.host + endpoint);
    unmuxSocket = ws; ws.binaryType = 'arraybuffer';
    status.textContent = unmuxWb
      ? 'UzeNetWhiteBoard: connecting to Whiteboard & Voice Hub (/whiteboard/ws)…'
      : unmuxEmu
      ? 'UzeNet Emulator Hub: connecting (Public ROMs & 2P Netplay)…'
      : unmuxUnos
      ? 'UzenetOS v2: connecting live UzeNet Radio over UMX1 WebSocket…'
      : 'UzenetTube: connecting over UMX1 WebSocket…';
    ws.onopen = () => {
      if (unmuxSocket !== ws) return;
      if (Module._web_umx_set_connected) Module._web_umx_set_connected(1);
      while (unmuxTxQueue.length) ws.send(unmuxTxQueue.shift());
      status.textContent = unmuxWb
        ? 'UzeNetWhiteBoard connected (16-color shared canvas + multi-user voice). Arrows+S draw/click · Q tool · W color · Tab brush · Shift PTT · Enter menu.'
        : unmuxEmu
        ? 'UzeNet Emulator Hub connected (Public ROMs & 2P Netplay). Use L/R or Left/Right for SD / PUBLIC / NET2P tabs.'
        : unmuxUnos
        ? 'UzenetOS v2 online (ESP8266 Coprocessor + live UzeNet Radio). Arrows+S/A move/click (or enable Mouse in Input menu); Start → Music Player → Radio → Play.'
        : 'UzenetTube online (UMX1). Press S (A) to play, W (X) for thumbnail, Q (Y) to search, Shift (L/R) to seek.';
    };
    ws.onmessage = event => {
      if (unmuxSocket !== ws || typeof event.data === 'string') return;
      const bytes = new Uint8Array(event.data);
      if (bytes.length < 3) return;
      if (unmuxTube && !unmuxUnos && !unmuxEmu && !unmuxWb && bytes[0] === 1 && bytes[1] === 3) {
        if (unmuxWsInflight > 0) unmuxWsInflight--;
        unmuxWsLastAsk = performance.now();
      }
      unmuxRxQueue.push(bytes);
      if (unmuxRxQueue.length > 64) unmuxRxQueue.shift();
      metrics.received += bytes.length;
      drainUnmuxRx();
    };
    ws.onclose = () => {
      if (unmuxSocket !== ws) return;
      unmuxSocket = null;
      if (Module._web_umx_set_connected) Module._web_umx_set_connected(0);
      if (unmuxWb) status.textContent = 'UzeNetWhiteBoard offline (solo canvas remains active).';
      else if (unmuxEmu) status.textContent = 'UzeNet Emulator Hub offline (local SD play remains active).';
      else if (unmuxUnos) status.textContent = 'UzenetOS v2: desktop & 3-voice Synth active locally (Radio offline).';
      else if (unmuxTube) status.textContent = 'UzenetTube disconnected. Click Connect online to reconnect.';
    };
    ws.onerror = () => {
      if (unmuxSocket === ws) status.textContent = unmuxWb
        ? 'UzeNetWhiteBoard Hub unavailable (solo canvas remains active).'
        : unmuxEmu
        ? 'UzeNet Emulator Hub unavailable (local SD play remains active).'
        : unmuxUnos
        ? 'UzenetOS v2: Radio server unavailable (desktop & Synth remain active).'
        : 'UzenetTube connection error. Click Connect online to retry.';
    };
  }
  Module.uzenetUnmuxOpen = line => { if (typeof line === 'string' && line.includes('555a5742')) { unmuxWb = true; unmuxEmu = false; unmuxTube = false; } else if (typeof line === 'string' && line.includes('55454d55')) { unmuxEmu = true; unmuxWb = false; unmuxTube = false; } else if (!unmuxUnos && !unmuxEmu && !unmuxWb) unmuxTube = true; openUnmux(); };
  Module.uzenetUnmuxClose = () => { closeUnmux(unmuxWb ? 'UzeNetWhiteBoard session closed.' : unmuxEmu ? 'UzeNet Emulator Hub closed.' : unmuxUnos ? 'UzenetOS v2 Radio closed.' : 'UzenetTube closed.'); };
  Module.uzenetUmxTx = bytes => {
    if (!unmuxUnos && !unmuxEmu && !unmuxWb) unmuxTube = true;
    if (!unmuxSocket) openUnmux();
    if (unmuxTube && !unmuxUnos && !unmuxEmu && !unmuxWb && bytes.length >= 4 && bytes[0] === 4 && bytes[1] === 0) {
      if (bytes.length === 5 && bytes[3] === 0x20 && unmuxSocket && unmuxSocket.readyState === 1) {
        unmuxTubeActive = true;
        drainUnmuxRx();
        topUpTubeCredits(true);
        return;
      }
      if (bytes.length >= 6 && (bytes[3] === 0x02 || bytes[3] === 0x03 || bytes[3] === 0x04 || bytes[3] === 0x05 || bytes[3] === 0x06)) {
        unmuxTubeActive = false;
        unmuxWsInflight = 0;
        unmuxRxQueue = unmuxRxQueue.filter(f => f[0] !== 1);
      }
    }
    if (unmuxSocket && unmuxSocket.readyState === 1) {
      unmuxSocket.send(bytes); metrics.sent += bytes.length;
    } else if (unmuxTxQueue.length < 32) {
      unmuxTxQueue.push(bytes);
    }
    drainUnmuxRx();
  };
  let radioRx = [], radioRxOffset = 0;
  function drainRadio() {
    while (radioRxOffset < radioRx.length) {
      if (!Module._web_uart_push(radioRx[radioRxOffset])) break;
      radioRxOffset++;
    }
    if (radioRxOffset === radioRx.length) { radioRx = []; radioRxOffset = 0; }
  }
  let canReset = false, resetting = false;
  let lastError = '', waitingSince = 0, waitingOp = 0;
  let gauntlet = false, matchActive = false, waitingTag = -1, inputWaitingSince = 0;
  let sweeper = false, sweeperGrants = 0, sweeperGrantTag = -1;
  const errors = {
    1:'The game sent an invalid network request.', 2:'Network requests arrived out of sequence.',
    3:'The match is unavailable or has ended. Reconnect and select UzeNet again.',
    4:'The server or peer connection failed.', 5:'The session reached its limit. Start a new match.',
    6:'Game states diverged. Both players should use the same ROM build.',
    7:'The players could not agree on network settings.', 8:'Player or match information was invalid.',
    9:'The match ended or another player left.', 10:'The players could not synchronize.',
    11:'The session timed out while waiting for another player.'
  };
  function observer(receive) {
    let frame = [], escaped = false, started = false;
    return byte => {
      if (byte === 126) {
        if (started && frame.length >= 4) {
          let crc = 0;
          for (const value of frame) {
            crc ^= value;
            for (let i=0;i<8;i++) crc = ((crc<<1) ^ (crc&128 ? 7 : 0)) & 255;
          }
          if (crc === 0) {
            if (!receive && frame[0] === 0x30) {
              if (!waitingSince) waitingSince = Date.now();
              waitingOp = frame[2]; waitingTag = frame[1];
              if (waitingOp === 1) {
                lastError = ''; matchActive = false; inputWaitingSince = 0;
                gauntlet = String.fromCharCode(...frame.slice(3,11)) === 'GAUNTLET';
                sweeper = String.fromCharCode(...frame.slice(3,11)) === 'UZSWPR01';
                sweeperGrants = 0; sweeperGrantTag = -1;
              }
              if (gauntlet && !matchActive && !lastError && (waitingOp === 1 || waitingOp === 28 || (waitingOp === 26 && frame.length === 4)))
                status.textContent = 'UzeNet: connecting to the game service...';
            } else if (receive && frame[0] === 0xb1 && (!gauntlet || frame[1] === waitingTag)) {
              waitingSince = 0;
              if (sweeper && waitingOp === 3 && frame[1] === waitingTag &&
                  frame.length === 8 && (frame[2] & ~0x40) === 0x80 && frame[1] !== sweeperGrantTag) {
                // Three settings exchanges precede the shared game. Repeated
                // replies to one transaction must not advance this threshold.
                sweeperGrants = Math.min(3, sweeperGrants + 1); sweeperGrantTag = frame[1];
              }
              if (frame[2] & 0x10) {
                if (sweeper && sweeperGrants === 3 && waitingOp === 3 && !lastError &&
                    frame.length === 5 && (frame[2] & ~0x40) === 0x10 && frame[3] === 3) {
                  // This cartridge retries established-game NOT_READY while
                  // UDP rebind completes. A real subsequent RUN restores the
                  // normal banner; stale retry replies cannot latch an error.
                  if (frame[1] === waitingTag)
                    status.textContent = 'UzeNet: restoring connection. Local actions stay pending.';
                } else if (gauntlet && (waitingOp === 1 || waitingOp === 2 || waitingOp === 3) && !lastError &&
                    frame.length === 5 && (frame[2] & ~0x40) === 0x10 && frame[3] === 2) {
                  status.textContent = matchActive ? 'UzeNet: restoring connection. Local actions stay pending.' : 'UzeNet: connecting to the game service...';
                } else {
                  lastError = `UzeNet E${frame[3]}: ${errors[frame[3]] || 'The match failed.'}`;
                  status.textContent = lastError + ' Reconnect before trying another match.';
                }
              } else if (!lastError && gauntlet) {
                const result = frame[2] & ~0x40; // OOB availability is independent.
                if (waitingOp === 3) {
                  if (result === 0 && !inputWaitingSince) inputWaitingSince = Date.now();
                  else if (result === 0x80) {
                    inputWaitingSince = 0;
                    if (matchActive)
                      status.textContent = 'UzeNet: multiplayer match connected. Keep game tabs visible.';
                  }
                }
                if (result === 8 && waitingOp === 3) {
                  matchActive = false; inputWaitingSince = 0;
                  status.textContent = 'UzeNet: player found. Synchronizing the game...';
                } else if (result === 0x80) {
                  if (waitingOp === 2 && frame.length === 11) {
                    status.textContent = ((frame[4] & 15) & ((frame[4] & 15) - 1)) ?
                      'UzeNet: player found. Synchronizing the game...' :
                      'UzeNet: waiting for other players. All players need the same ROM build.';
                  } else if (waitingOp === 22) {
                    matchActive = true;
                    status.textContent = 'UzeNet: multiplayer match connected. Keep game tabs visible.';
                  } else if (waitingOp === 1 && frame.length === 11) {
                    // Deferred START can return the MATCH payload directly.
                    status.textContent = ((frame[4] & 15) & ((frame[4] & 15) - 1)) ?
                      'UzeNet: player found. Synchronizing the game...' :
                      'UzeNet: waiting for other players. All players need the same ROM build.';
                  }
                }
              } else if (!lastError && frame[2] & 0x80) {
                const text = 'Online - match connected. Keep this tab visible during play.';
                if (status.textContent !== text) status.textContent = text;
              }
            }
          }
        }
        frame = []; escaped = false; started = true; return;
      }
      if (!started) return;
      if (escaped) { byte ^= 32; escaped = false; }
      else if (byte === 125) { escaped = true; return; }
      if (frame.length < 32) frame.push(byte); else started = false;
    };
  }
  let watchTx = observer(false), watchRx = observer(true);
  setInterval(() => {
    if (connected && !lastError && gauntlet && matchActive && inputWaitingSince && Date.now()-inputWaitingSince > 10000)
      status.textContent = 'UzeNet: waiting for player input. Keep game tabs visible and check the other connections.';
    else if (connected && !lastError && waitingSince && Date.now()-waitingSince > 10000)
      status.textContent = waitingOp === 1 ? 'Waiting for a compatible player. Both players need the same ROM build.' :
        'Waiting for the other player. They may still be loading; keep both game tabs visible.';
  }, 1000);
  const metrics = {sent: 0, received: 0, packetsSent: 0, packetsReceived: 0};
  Module.uzenetMetrics = metrics;

  function disconnect(message) {
    clearTimeout(radioRetryTimer); radioRetryTimer = null;
    if (socket && connected && lichess) {
      // Finish an AI game or cancel a search before closing the Room link.
      try { socket.send(new Uint8Array([0xf6, 1, 0x0a])); } catch (_) {}
    }
    connected = false; pending = []; resetting = false; canReset = false;
    radioRx = []; radioRxOffset = 0;
    if (Module._web_uart_connect) Module._web_uart_connect(0);
    const old = socket; socket = null;
    if (old) old.close();
    button.textContent = (!signedIn && guestsEnabled) ? 'Connect as guest' : 'Connect online';
    waitingSince = 0;
    matchActive = false; waitingTag = -1; inputWaitingSince = 0;
    watchTx = observer(false); watchRx = observer(true);
    const msg = (lastError ? lastError + ' ' : '') + (message || 'Offline. Connect before choosing UzeNet in your game.');
    if (!signedIn && guestsEnabled) setGuestStatus(msg);
    else status.textContent = msg;
  }
  function retryRadio(message, keepRadioCpu = false) {
    const eligible = radio && !stud && !farkle && !holdem && !connectFour && !reversi && !fujinet && !lichess;
    disconnect(message);
    if (!eligible || radioRetries >= 3) return;
    const delay = [2000, 5000, 15000][radioRetries++];
    status.textContent = `${message} Reconnecting Radio (${radioRetries}/3)…`;
    radioRetryTimer = setTimeout(() => { radioRetryTimer = null; connectOnline(lastGuest, true, keepRadioCpu); }, delay);
  }
  Module.uzenetByte = value => {
    if (!connected || !socket) return;
    if (radio) { pending.push(value); if(pending.length > 512) disconnect('Radio send queue full. Reconnect.'); return; }
    watchTx(value);
    if (localFirmware) { metrics.sent++; return; }
    pending.push(value);
    if (pending.length > 128) { disconnect('Invalid UART record. Reload the ROM before reconnecting.'); return; }
    if (value === 126 && pending.length > 1) {
      if (socket.bufferedAmount > 4096) { disconnect('Connection cannot keep up. Please reconnect.'); return; }
      socket.send(new Uint8Array(pending)); metrics.sent += pending.length; pending = [];
    }
  };
  Module.uzenetReply = value => { watchRx(value); metrics.received++; };
  Module.uzenetPacket = (kind, bytes) => {
    if (!connected || !socket || !localFirmware) return;
    if (socket.bufferedAmount > 65536) { disconnect('Connection cannot keep up. Please reconnect.'); return; }
    const record = new Uint8Array(bytes.length + 1);
    record[0] = kind; record.set(bytes, 1); socket.send(record); metrics.packetsSent++;
  };
  setInterval(() => {
    if (unmuxRxQueue.length) drainUnmuxRx();
    if (connected && radio) drainRadio();
    if (connected && radio && pending.length) {
      if (socket.bufferedAmount > 8192) { disconnect('Radio connection cannot keep up. Reconnect.'); return; }
      socket.send(new Uint8Array(pending)); metrics.sent += pending.length; pending = [];
    } else if (connected && localFirmware && !radio) Module._web_net_tick();
  }, 5);
  Module.uzenetReset = () => {
    if (radio && !stud && !farkle && !holdem && !connectFour && !reversi && !fujinet && !lichess) {
      retryRadio('Radio is reopening its connection.', true); return;
    }
    if (!socket || !localFirmware || !canReset) {
      disconnect('The game closed its network session. Connect online to start another match.'); return;
    }
    if (resetting) return;
    resetting = true; connected = false; pending = []; waitingSince = 0; lastError = '';
    matchActive = false; waitingTag = -1; inputWaitingSince = 0;
    watchTx = observer(false); watchRx = observer(true);
    Module._web_uart_connect(0);
    status.textContent = 'Leaving the previous matchâ€¦';
    socket.send(new Uint8Array([3]));
  };
  async function connectOnline(asGuest = false, retry = false, keepRadioCpu = false) {
    if (unmuxTube || unmuxWb) {
      if (unmuxSocket) closeUnmux(unmuxWb ? 'UzeNetWhiteBoard disconnected. Click Connect online to reconnect.' : 'UzenetTube disconnected. Click Connect online to reconnect.');
      else openUnmux();
      return;
    }
    clearTimeout(radioRetryTimer); radioRetryTimer = null;
    if (!retry) radioRetries = 0;
    lastGuest = asGuest;
    if (socket) { disconnect(); return; }
    button.disabled = guest.disabled = true;
    try {
      let user = {};
      if (!asGuest) {
      const response = await fetch('/api/me', {credentials: 'same-origin', cache: 'no-store'});
      if (!response.ok) throw new Error('Sign in first using the Account link, then return here.');
      user = await response.json();
      }
      lastError = '';
      status.textContent = 'Connecting to UzeNetâ€¦';
      localFirmware = typeof Module._web_net_receive === 'function';
      const packetPath = localFirmware && !radio ? '/browser/packets' : '/browser/ws';
      const ws = new WebSocket((location.protocol === 'https:' ? 'wss://' : 'ws://') + location.host + packetPath);
      socket = ws; ws.binaryType = 'arraybuffer';
      if (radio && !Module._web_uart_radio) throw new Error('Reload this page to update Radio support.');
      if (Module._web_uart_radio) Module._web_uart_radio(radio ? 1 : 0);
      ws.onopen = () => ws.send(JSON.stringify({...asGuest ? {guest:true, guest_reuse:true, ...(savedGuestToken ? {guest_token:savedGuestToken} : {})} : {csrf: user.csrf_token},
        ...(boneRejoin ? {rejoin:true, resume_token:savedRejoin?.guest === asGuest ? savedRejoin.token : ''} : {}),
        protocol: radio ? (lichess ? 'lichess-v1' : fujinet ? 'fujinet-v1' : reversi ? 'reversi-v1' : connectFour ? 'connect-four-v1' : holdem ? 'holdem-v1' : farkle ? 'farkle-v1' : stud ? 'stud-v1' : 'radio-v1') : localFirmware ? 'packets-v1' : 'uart-v4'}));
      ws.onmessage = event => {
        if (socket !== ws) return;
        if (typeof event.data === 'string') {
          const info = JSON.parse(event.data);
          if (info.status === 'reset' && resetting) {
            resetting = false; connected = true; Module._web_uart_connect(1);
            status.textContent = 'Online — ready for another match. Select UzeNet in your game.';
            return;
          }
          if (info.status === 'connected') {
            if (asGuest && info.guest_token) {
              savedGuestToken = String(info.guest_token);
              try { sessionStorage.setItem('uzenet-browser-guest-token', savedGuestToken); } catch (_) {}
            }
            if (boneRejoin && info.rejoin_token) {
              savedRejoin = {guest:asGuest, token:info.rejoin_token};
              try { sessionStorage.setItem('uzenet-boneshakers-rejoin', JSON.stringify(savedRejoin)); } catch (_) {}
            }
            Module.uzenetPlayerName = String(info.player || '');
            if (info.protocol !== (radio ? (lichess ? 'lichess-v1' : fujinet ? 'fujinet-v1' : reversi ? 'reversi-v1' : connectFour ? 'connect-four-v1' : holdem ? 'holdem-v1' : farkle ? 'farkle-v1' : stud ? 'stud-v1' : 'radio-v1') : localFirmware ? 'packets-v1' : 'uart-v4')) { disconnect('Browser update required. Reload this page.'); return; }
            canReset = info.reset === true;
            // The cartridge can time out before the listener clicks Connect.
            // Start its bootstrap only after the browser's TLS link is ready.
            if (radio && !stud && !farkle && !holdem && !connectFour && !reversi && !fujinet && !lichess) {
              Module._web_uart_connect(0);
              if (!keepRadioCpu && (!Module._main_web_restart_radio || !Module._main_web_restart_radio())) {
                disconnect('Reload this page and load Radio again to update its connection support.'); return;
              }
            }
            connected = true; Module._web_uart_connect(1);
            button.textContent = 'Disconnect';
            const connectedText = lichess ? `Connected as ${info.player} — Lichess is online. Press START in the game.` : fujinet ? `Connected as ${info.player} - FujiNet game is online. Press START in the game if it asks to retry.` : reversi ? `Connected as ${info.player} - Reversi is online. Press START in the game if it asks to retry.` : connectFour ? `Connected as ${info.player} - Connect Four is online. Press START in the game if it asks to retry.` : farkle ? `Connected as ${info.player} - Fujirkle is online. Press START in the game if it asks to retry.` : (stud || holdem) ? `Connected as ${info.player} — Poker is online. Press START in the game if it asks to retry.` : radio ? `Connected as ${info.player} — Radio is online. Starting Radio automatically.` : `Connected as ${info.player} — choose UzeNet in your game. Browser traffic uses the relay.`;
            if (asGuest) setGuestStatus(connectedText);
            else status.textContent = connectedText;
            Module.canvas.focus({preventScroll:true});
          }
        } else {
          if (resetting) return;
          const bytes = new Uint8Array(event.data);
          if (radio) {
            if (radioRx.length-radioRxOffset+bytes.length > 65536) {
              disconnect('Radio cannot keep up. Keep this tab visible and reconnect.'); return;
            }
            if (radioRxOffset) { radioRx = radioRx.slice(radioRxOffset); radioRxOffset = 0; }
            for (const byte of bytes) radioRx.push(byte);
            metrics.received += bytes.length;
            drainRadio(); return;
          }
          if (localFirmware && !radio) {
            if (bytes.length < 2 || bytes.length > 73) { disconnect('Invalid network packet. Reconnect.'); return; }
            HEAPU8.set(bytes.subarray(1), Module._web_net_buffer());
            if (!Module._web_net_receive(bytes[0], bytes.length-1)) { disconnect('Invalid network response. Reconnect.'); return; }
            metrics.packetsReceived++; return;
          }
          for (const byte of bytes) {
            if (!radio) watchRx(byte);
            if (!Module._web_uart_push(byte)) { disconnect('UART queue full. Reload the ROM and reconnect.'); return; }
          }
          metrics.received += bytes.length;
        }
      };
      ws.onclose = event => {
        if (socket !== ws) return;
        const message = event.reason || 'The connection closed.';
        if ((connected || retry) && [1000,1001,1006,1011,1012].includes(event.code)) retryRadio(message);
        else disconnect(message + ' Connect again to retry.');
      };
      ws.onerror = () => { if (socket === ws) status.textContent = 'Connection interrupted; waiting for reconnect…'; };
    } catch (error) { disconnect(error.message); }
    finally { button.disabled = guest.disabled = false; }
  }
  button.addEventListener('click', async () => {
    await authReady;
    connectOnline(!signedIn && guestsEnabled);
  });
  guest.addEventListener('click', () => connectOnline(true));
  document.addEventListener('uzenet-rom-loaded', async () => {
    if (unmuxTube || unmuxUnos || unmuxEmu || unmuxWb) return;
    await authReady;
    if (!signedIn && guestsEnabled && !socket) connectOnline(true);
  });
  document.addEventListener('uzenet-rom-change', event => {
    boneRejoin = event?.detail?.roomRomId === 'BONESHK1';
    closeUnmux();
    unmuxTube = event?.detail?.roomRomId === 'UZTUBE01';
    unmuxUnos = event?.detail?.roomRomId === 'UNOS0002';
    unmuxWb = event?.detail?.roomRomId === 'UZWB0001';
    unmuxEmu = ['UINTV001','UCOLECO1','UATOM001','UPETEM01','U2600001'].includes(event?.detail?.roomRomId);
    disconnect(unmuxWb ? 'Loading UzeNetWhiteBoard (16-Color Coprocessor + Multi-User Voice)…' : unmuxEmu ? 'Loading Emulator (SD + Public ROMs + 2P Netplay)…' : unmuxUnos ? 'Loading UzenetOS v2 (ESP8266 Coprocessor)…' : unmuxTube ? 'Loading UzenetTube — auto-connecting over UMX1…' : 'ROM changed. Connect online or as a guest.');
    gauntlet = event?.detail?.roomRomId === 'GAUNTLET';
    stud = event?.detail?.roomRomId === 'FN5STUD1';
    fujinet = ['FUJITZEE','FNBATTLE','FNCHECK1','FNBACKGM','FNCHNCK1'].includes(event?.detail?.roomRomId);
    reversi = event?.detail?.roomRomId === 'FNREVRS1';
    connectFour = event?.detail?.roomRomId === 'FNCONN41';
    holdem = event?.detail?.roomRomId === 'FNHOLDEM';
    farkle = event?.detail?.roomRomId === 'FNFARKL1';
    lichess = event?.detail?.roomRomId === 'UZCHESS1';
    radio = lichess || stud || farkle || holdem || connectFour || reversi || fujinet || event?.detail?.roomRomId === 'UZRADIO1';
  });
  document.getElementById('rom').addEventListener('change', async event => {
    boneRejoin = false;
    closeUnmux(); unmuxTube = false; unmuxUnos = false; unmuxEmu = false; unmuxWb = false;
    disconnect('ROM changed. Connect online or as a guest.'); gauntlet = false; radio = false; stud = false; farkle = false; holdem = false; connectFour = false; reversi = false; fujinet = false; lichess = false;
    const file = event.target.files[0];
    if(file){
      const bytes = new Uint8Array(await file.slice(0,65536).arrayBuffer());
      const identity = new TextDecoder('latin1').decode(bytes);
      unmuxTube = identity.includes('UZROMID1UZTUBE01');
      unmuxUnos = identity.includes('UZROMID1UNOS0002');
      unmuxWb = identity.includes('UZROMID1UZWB0001');
      unmuxEmu = ['UINTV001','UCOLECO1','UATOM001','UPETEM01','U2600001'].some(id => identity.includes('UZROMID1'+id));
      if ((unmuxUnos || unmuxTube || unmuxEmu || unmuxWb) && Module._web_uart_unmux) Module._web_uart_unmux(1);
      boneRejoin = identity.includes('UZROMID1BONESHK1');
      gauntlet = identity.includes('UZROMID1GAUNTLET') || identity.slice(14,46).split('\0')[0] === 'Gauntlet';
      stud = identity.includes('UZROMID1FN5STUD1');
      fujinet = ['FUJITZEE','FNBATTLE','FNCHECK1','FNBACKGM','FNCHNCK1'].some(id => identity.includes('UZROMID1'+id));
      reversi = identity.includes('UZROMID1FNREVRS1');
      connectFour = identity.includes('UZROMID1FNCONN41');
      holdem = identity.includes('UZROMID1FNHOLDEM');
      farkle = identity.includes('UZROMID1FNFARKL1');
      lichess = identity.includes('UZROMID1UZCHESS1') || identity.includes('UZCHESS1');
      radio = lichess || stud || farkle || holdem || connectFour || reversi || fujinet || identity.includes('UZROMID1UZRADIO1');
    }
  });
  window.addEventListener('pagehide', () => { closeUnmux(); disconnect(); });
})();
