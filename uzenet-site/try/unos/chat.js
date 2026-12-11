/* Browser-only chat; match membership and display names are server assigned. */
(() => {
  const panel = document.createElement('aside');
  panel.id = 'browserChat';
  panel.innerHTML = '<h2>Match chat</h2><p id="chatStatus" role="status"></p><div id="chatLog" role="log" aria-label="Match messages" aria-live="polite"></div><form><fieldset disabled><label for="chatText">Message</label><input id="chatText" maxlength="240" autocomplete="off"><button type="submit">Send</button></fieldset></form><small>Browser players in your match only. Escape returns to the game.</small>';
  const screen = document.getElementById('screen');
  const layout = document.createElement('main');
  layout.id = 'playLayout';
  screen.before(layout); layout.append(screen, panel);
  const style = document.createElement('style');
  style.textContent = '#playLayout{display:flex;justify-content:center;align-items:flex-start;gap:20px;padding:12px;flex-wrap:wrap}#screen{min-width:0;max-width:100%}#browserChat{box-sizing:border-box;width:320px;max-width:100%;padding:16px;background:#232b36;border:1px solid #435064;border-radius:12px;text-align:left}#browserChat h2{margin:0;font-size:20px}#chatStatus{font-size:14px;min-height:2.8em}#chatLog{height:240px;overflow-y:auto;overflow-wrap:anywhere;background:#161c24;padding:10px;border-radius:6px}#chatLog p{margin:0 0 10px}#browserChat fieldset{border:0;padding:12px 0;min-width:0}#chatText{box-sizing:border-box;width:100%;padding:8px}#browserChat small{color:#c0ccdc}';
  document.head.append(style);
  const status = panel.querySelector('#chatStatus'), log = panel.querySelector('#chatLog');
  const form = panel.querySelector('form'), fieldset = panel.querySelector('fieldset');
  const input = panel.querySelector('input');
  let socket = null, enabled = false;
  function state(ready, message) {
    enabled = ready; fieldset.disabled = !ready; status.textContent = message;
  }
  function reset() {
    log.replaceChildren(); input.value = '';
    state(false, 'Join a match to chat with its browser players.');
  }
  function disconnect(message = 'Connect online to use match chat.') {
    const old = socket; socket = null;
    if (old) old.close();
    reset(); state(false, message);
  }
  Module.browserChat = {
    reset, disconnect,
    connect(token) {
      disconnect();
      if (!token) { state(false, 'Chat requires a signed-in account with chat access.'); return; }
      state(false, 'Connecting chat…');
      const ws = socket = new WebSocket((location.protocol === 'https:' ? 'wss://' : 'ws://') + location.host + '/browser/chat');
      ws.onopen = () => { if (socket === ws) ws.send(JSON.stringify({token})); };
      ws.onmessage = event => {
        if (socket !== ws) return;
        let data;
        try { data = JSON.parse(event.data); } catch (_) { return; }
        if (data.type === 'chat_state') {
          reset();
          state(data.enabled === true, data.enabled ? 'Chatting with browser players in this match.' : 'Join a match to chat with its browser players.');
        } else if (data.type === 'chat_message' && enabled) {
          const line = document.createElement('p'), name = document.createElement('strong');
          name.textContent = String(data.name) + ': ';
          line.append(name, document.createTextNode(String(data.text))); log.append(line);
          while (log.childElementCount > 100) log.firstElementChild.remove();
          log.scrollTop = log.scrollHeight;
        } else if (data.type === 'chat_error') status.textContent = String(data.text);
      };
      ws.onclose = () => { if (socket === ws) disconnect('Chat disconnected. Reconnect online to retry.'); };
    }
  };
  form.addEventListener('submit', event => {
    event.preventDefault();
    const text = input.value.trim();
    if (!enabled || !socket || socket.readyState !== 1 || !text) return;
    if (socket.bufferedAmount > 4096) { state(false, 'Chat connection is too slow. Reconnect online.'); return; }
    socket.send(JSON.stringify({text})); input.value = '';
  });
  // Keep typing from reaching SDL's window keyboard listeners.
  for (const type of ['keydown', 'keyup', 'keypress']) panel.addEventListener(type, event => {
    event.stopPropagation();
    if (event.key === 'Escape') { event.preventDefault(); Module.canvas.focus({preventScroll:true}); }
  });
  disconnect();
})();
