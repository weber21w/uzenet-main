/* Run the library against native-control events and SDL-style global listeners. */
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const crypto = require('node:crypto').webcrypto;
const listeners = new Map(), elements = new Map();
let globalEvents = 0;
function element(id) {
  return {
    children: [], disabled: false,
    addEventListener(type, callback) {
      const key = id + ':' + type;
      if (!listeners.has(key)) listeners.set(key, []);
      listeners.get(key).push(callback);
    },
    replaceChildren() { this.children = []; },
    appendChild(child) { this.children.push(child); },
  };
}
function dispatch(id, type) {
  const event = {
    defaultPrevented: false, stopped: false,
    preventDefault() { this.defaultPrevented = true; },
    stopPropagation() { this.stopped = true; },
  };
  for (const callback of listeners.get(id + ':' + type) || []) callback(event);
  // SDL's document/window listeners consume events that reach them.
  if (!event.stopped && ['mouseup', 'keydown', 'keyup', 'keypress'].includes(type)) {
    globalEvents++; event.preventDefault();
  }
  return event;
}
const roms = process.argv[3] ? JSON.parse(fs.readFileSync(process.argv[3], 'utf8')).roms
  : Array.from({length: 37}, (_, i) => ({id: i + 1,
  title: i === 31 ? 'Street Fighter Alpha 2' : 'Game ' + (i + 1),
  file_name: 'game.uze', file_size: i === 31 ? 84941740 : 1024,
  sha256: 'a'.repeat(64), build: 1}));
const context = {crypto, Module: {ready: true}, document: {
  getElementById(id) { if (!elements.has(id)) elements.set(id, element(id)); return elements.get(id); },
  createElement() { return element('option'); }, addEventListener() {},
}, fetch: async () => ({ok: true, json: async () => ({roms})})};
const script = process.argv[2] || path.join(__dirname, '../uzenet-site/try/library.js');
vm.runInNewContext(fs.readFileSync(script, 'utf8'), context);
setImmediate(() => {
  const list = elements.get('gameLibrary');
  assert.equal(list.children.length, 37);
  assert.ok(list.children.some(option => /Street Fighter Alpha 2/.test(option.textContent)));
  assert.equal(list.disabled, false);
  assert.equal(elements.get('loadGame').disabled, false);
  for (const type of ['mousedown', 'mouseup', 'click', 'keydown', 'keyup', 'keypress']) {
    const event = dispatch('gameLibrary', type);
    assert.equal(event.defaultPrevented, false, type + ' must retain native behavior');
  }
  assert.equal(globalEvents, 0, 'selector events must not reach SDL');
  assert.equal(dispatch('canvas', 'mouseup').defaultPrevented, true);
  assert.equal(dispatch('canvas', 'keydown').defaultPrevented, true);
  assert.equal(globalEvents, 2, 'game canvas events must still reach SDL');
  console.log('PASS: 37 choices including SFA2; native selector events preserved; canvas input retained.');
});
