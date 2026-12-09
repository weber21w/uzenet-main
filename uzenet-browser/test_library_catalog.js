/* Catalog size regression: exercise the actual library refresh without WASM. */
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const crypto = require('node:crypto').webcrypto;
const path = require('node:path');
const elements = new Map();
function element() {
  return {children: [], addEventListener() {}, replaceChildren() {this.children = [];},
    appendChild(child) {this.children.push(child);}};
}
const game = (id, size, extra = {}) => ({id, title: 'Game '+id, file_name: 'game.uze',
  file_size: size, sha256: 'a'.repeat(64), build: 3, ...extra});
const roms = [game(1, 1024), game(24, 83882777, {title: 'Mortal Kombat'}),
  game(2, 128*1024*1024), game(3, 128*1024*1024+1), game(4, -1),
  game(5, 1024, {sha256: 'invalid'}), game(6, 1024, {file_name: 'game.exe'})];
const context = {crypto, Module: {ready: true}, document: {
  getElementById(id) {if (!elements.has(id)) elements.set(id, element()); return elements.get(id);},
  createElement: element, addEventListener() {},
}, fetch: async url => ({ok: true, json: async () => ({roms})})};
vm.runInNewContext(fs.readFileSync(path.join(__dirname, '../uzenet-site/try/library.js'), 'utf8'), context);
setImmediate(() => {
  assert.deepEqual(elements.get('gameLibrary').children.map(option => option.value), ['1', '24', '2']);
  assert.match(elements.get('gameLibrary').children[1].textContent, /Mortal Kombat/);
  assert.equal(elements.get('gameLibrary').disabled, false);
  assert.equal(elements.get('loadGame').disabled, false);
  console.log('PASS: 80 MiB Mortal Kombat is listed; 128 MiB limit and invalid-entry rejection retained.');
});
