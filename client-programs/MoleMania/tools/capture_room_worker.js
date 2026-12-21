#!/usr/bin/env node
/* Process one original-engine room save state, capture both layers, and emit
 * disk-backed neighbor states. A fresh Node process per room bounds memory. */
'use strict';

const fs = require('fs');
const path = require('path');
const Gameboy = require('serverboy');

if (process.argv.length !== 5) {
  console.error('usage: capture_room_worker.js ROM STATE_JSON OUTPUT_DIR');
  process.exit(2);
}

const [romPath, statePath, outputDir] = process.argv.slice(2);
fs.mkdirSync(outputDir, {recursive: true});
fs.mkdirSync(path.join(outputDir, 'neighbors'), {recursive: true});

function coreOf(gb) {
  const key = Object.keys(gb).find((name) => gb[name] && gb[name].gameboy);
  if (!key) throw new Error('unsupported serverboy interface layout');
  return gb[key].gameboy;
}
function frames(gb, count) { for (let i = 0; i < count; ++i) gb.doFrame(); }
function hold(gb, key, count) {
  for (let i = 0; i < count; ++i) { gb.pressKey(key); gb.doFrame(); }
}
function ppm(filename, rgba) {
  const rgb = Buffer.alloc(160 * 144 * 3);
  for (let s = 0, d = 0; d < rgb.length; s += 4, d += 3) {
    rgb[d] = rgba[s]; rgb[d + 1] = rgba[s + 1]; rgb[d + 2] = rgba[s + 2];
  }
  fs.writeFileSync(filename, Buffer.concat([Buffer.from('P6\n160 144\n255\n'), rgb]));
}
function capture(gb, name) {
  const core = coreOf(gb);
  const base = path.join(outputDir, name);
  ppm(base + '.ppm', gb.getScreen());
  fs.writeFileSync(base + '.memory.bin', Buffer.from(core.memory));
  fs.writeFileSync(base + '.vram.bin', Buffer.from(core.memory.slice(0x8000, 0x9800)));
  fs.writeFileSync(base + '.tilemaps.bin', Buffer.from(core.BGCHRBank1));
  if (core.cGBC) {
    fs.writeFileSync(base + '.vram-bank1.bin', Buffer.from(core.VRAM));
    fs.writeFileSync(base + '.tileattrs.bin', Buffer.from(core.BGCHRBank2));
    fs.writeFileSync(base + '.bg-palette.bin', Buffer.from(core.gbcBGRawPalette));
    fs.writeFileSync(base + '.obj-palette.bin', Buffer.from(core.gbcOBJRawPalette));
  }
  fs.writeFileSync(base + '.oam.bin', Buffer.from(core.memory.slice(0xfe00, 0xfea0)));
  fs.writeFileSync(base + '.json', JSON.stringify({
    level: core.memory[0xc9e4], room: core.memory[0xcfdb],
    pc: core.programCounter, sp: core.stackPointer,
    romBank: core.ROMBank1offs, romOffset: core.currentROMBank, cgb: core.cGBC
  }, null, 2) + '\n');
}
function placePlayer(core, x, y) {
  core.memory[0xc223] = y * 16 + 16;
  core.memory[0xc227] = x * 16 + 8;
}
function tile(core, x, y) { return core.BGCHRBank1[y * 64 + x * 2]; }

const gb = new Gameboy();
gb.loadRom(fs.readFileSync(romPath));
const state = JSON.parse(fs.readFileSync(statePath, 'utf8'));
coreOf(gb).saving(state);
frames(gb, 60);
const level = coreOf(gb).memory[0xc9e4];
const room = coreOf(gb).memory[0xcfdb];
const tag = `level${level + 1}_room_${String(room).padStart(2, '0')}`;
capture(gb, tag + '_surface');

const wallTiles = new Set([0xa8, 0xd0, 0x20]);
const exits = [];
for (let x = 0; x < 10; ++x) {
  if (!wallTiles.has(tile(coreOf(gb), x, 0))) exits.push([x, 0, 'UP']);
  if (!wallTiles.has(tile(coreOf(gb), x, 8))) exits.push([x, 8, 'DOWN']);
}
for (let y = 0; y < 9; ++y) {
  if (!wallTiles.has(tile(coreOf(gb), 0, y))) exits.push([0, y, 'LEFT']);
  if (!wallTiles.has(tile(coreOf(gb), 9, y))) exits.push([9, y, 'RIGHT']);
}

let underground = false;
const holes = [];
for (let y = 0; y < 9; ++y)
  for (let x = 0; x < 10; ++x)
    if (tile(coreOf(gb), x, y) === 0x50) holes.push([x, y]);

function tryDig(x, y) {
  const approaches = [[x - 1, y, 'RIGHT'], [x + 1, y, 'LEFT'],
                      [x, y - 1, 'DOWN'], [x, y + 1, 'UP']];
  for (const [startX, startY, direction] of approaches) {
    if (startX < 0 || startY < 0 || startX >= 10 || startY >= 9 ||
        wallTiles.has(tile(coreOf(gb), startX, startY))) continue;
    coreOf(gb).saving(state); frames(gb, 2);
    placePlayer(coreOf(gb), startX, startY); frames(gb, 30);
    hold(gb, Gameboy.KEYMAP[direction], 48); frames(gb, 30);
    hold(gb, Gameboy.KEYMAP.A, 3); frames(gb, 300);
    if (coreOf(gb).memory[0xff40] & 0x08) {
      capture(gb, tag + '_underground');
      return true;
    }
  }
  return false;
}

for (const [x, y] of holes) {
  if (tryDig(x, y)) { underground = true; break; }
}
if (!underground) {
  const softSites = [];
  coreOf(gb).saving(state); frames(gb, 2);
  for (let y = 1; y < 8; ++y)
    for (let x = 1; x < 9; ++x)
      if (tile(coreOf(gb), x, y) === 0x9f) softSites.push([x, y]);
  for (const [x, y] of softSites.slice(0, 24)) {
    if (tryDig(x, y)) { underground = true; break; }
  }
}
fs.writeFileSync(path.join(outputDir, tag + '_underground.attempted'),
                 underground ? 'captured\n' : 'unavailable\n');

const neighbors = [];
const roomCounts = [16, 18, 24, 30, 36, 42, 49, 16];
for (const [x, y, direction] of exits) {
  coreOf(gb).saving(state); frames(gb, 2); placePlayer(coreOf(gb), x, y); frames(gb, 30);
  hold(gb, Gameboy.KEYMAP[direction], 180); frames(gb, 360);
  const nextLevel = coreOf(gb).memory[0xc9e4];
  const nextRoom = coreOf(gb).memory[0xcfdb];
  if ((nextLevel !== level || nextRoom !== room) && nextLevel < 8 &&
      nextRoom < roomCounts[nextLevel]) {
    const filename = `level${nextLevel + 1}_${String(nextRoom).padStart(2, '0')}_from_${level + 1}_${String(room).padStart(2, '0')}_${direction}.json`;
    const destination = path.join(outputDir, 'neighbors', filename);
    fs.writeFileSync(destination, JSON.stringify(coreOf(gb).saveState()));
    neighbors.push({level: nextLevel, room: nextRoom, direction, state: destination});
  }
}

console.log(JSON.stringify({level, room, tag, underground, exits, neighbors}));
