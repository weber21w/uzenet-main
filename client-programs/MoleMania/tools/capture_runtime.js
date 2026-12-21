#!/usr/bin/env node
/*
 * Capture deterministic Game Boy runtime states for the native port tools.
 *
 * Dependency: npm install serverboy@0.0.7
 * The original ROM is an input and is never copied into the project.
 */
'use strict';

const fs = require('fs');
const path = require('path');
const Gameboy = require('serverboy');

if (process.argv.length !== 4) {
  console.error('usage: capture_runtime.js ROM OUTPUT_DIR');
  process.exit(2);
}

const romPath = process.argv[2];
const outputDir = process.argv[3];
fs.mkdirSync(outputDir, {recursive: true});

function privateCore(gb) {
  const key = Object.keys(gb).find((name) => gb[name] && gb[name].gameboy);
  if (!key) throw new Error('unsupported serverboy interface layout');
  return gb[key].gameboy;
}

function writePpm(filename, rgba) {
  const rgb = Buffer.alloc(160 * 144 * 3);
  for (let src = 0, dst = 0; dst < rgb.length; src += 4, dst += 3) {
    rgb[dst] = rgba[src];
    rgb[dst + 1] = rgba[src + 1];
    rgb[dst + 2] = rgba[src + 2];
  }
  fs.writeFileSync(filename,
    Buffer.concat([Buffer.from('P6\n160 144\n255\n'), rgb]));
}

function capture(gb, name) {
  const core = privateCore(gb);
  const base = path.join(outputDir, name);
  writePpm(base + '.ppm', gb.getScreen());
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
  fs.writeFileSync(base + '.io.bin', Buffer.from(core.memory.slice(0xff00, 0x10000)));
  fs.writeFileSync(base + '.json', JSON.stringify({
    pc: core.programCounter,
    sp: core.stackPointer,
    romBank: core.ROMBank1offs,
    romOffset: core.currentROMBank,
    lcdc: core.memory[0xff40],
    cgb: core.cGBC,
    vramBank: core.currVRAMBank,
    bgp: core.memory[0xff47],
    obp0: core.memory[0xff48],
    obp1: core.memory[0xff49]
  }, null, 2) + '\n');
}

function frames(gb, count) {
  for (let i = 0; i < count; ++i) gb.doFrame();
}

function tap(gb, key, settleFrames) {
  /* A three-frame press is reliable with serverboy's frame/input boundary. */
  for (let i = 0; i < 3; ++i) {
    gb.pressKey(key);
    gb.doFrame();
  }
  frames(gb, settleFrames);
}

function hold(gb, key, count) {
  for (let i = 0; i < count; ++i) {
    gb.pressKey(key);
    gb.doFrame();
  }
}

const gb = new Gameboy();
gb.loadRom(fs.readFileSync(romPath));

frames(gb, 240);
capture(gb, 'title');
tap(gb, Gameboy.KEYMAP.START, 240);
capture(gb, 'mode_select');
tap(gb, Gameboy.KEYMAP.A, 240);
capture(gb, 'file_select');
tap(gb, Gameboy.KEYMAP.A, 600);
capture(gb, 'intro');

/* Advance the opening story to the first controllable room. */
for (let i = 0; i < 44; ++i) tap(gb, Gameboy.KEYMAP.A, 150);
frames(gb, 60);
capture(gb, 'first_room_above');

/* Branch from one state to collect both facing directions and the lower map. */
const roomState = privateCore(gb).saveState();
privateCore(gb).saving(roomState);
frames(gb, 2);
hold(gb, Gameboy.KEYMAP.B, 6);
capture(gb, 'first_room_empty_grab_early');
hold(gb, Gameboy.KEYMAP.B, 69);
capture(gb, 'first_room_empty_grab_middle');
hold(gb, Gameboy.KEYMAP.B, 34);
capture(gb, 'first_room_empty_grab_late');
privateCore(gb).saving(roomState);
frames(gb, 2);
hold(gb, Gameboy.KEYMAP.LEFT, 6);
capture(gb, 'first_room_walk_left');
privateCore(gb).saving(roomState);
frames(gb, 2);
hold(gb, Gameboy.KEYMAP.RIGHT, 6);
capture(gb, 'first_room_walk_right');
privateCore(gb).saving(roomState);
frames(gb, 2);
tap(gb, Gameboy.KEYMAP.A, 300);
capture(gb, 'first_room_underground');
const undergroundState = privateCore(gb).saveState();
privateCore(gb).saving(undergroundState);
hold(gb, Gameboy.KEYMAP.B, 1);
capture(gb, 'first_room_peek_transition');
hold(gb, Gameboy.KEYMAP.B, 3);
capture(gb, 'first_room_peek_early');
hold(gb, Gameboy.KEYMAP.B, 13);
capture(gb, 'first_room_peek_a');
hold(gb, Gameboy.KEYMAP.B, 13);
capture(gb, 'first_room_peek_b');
privateCore(gb).saving(roomState);
frames(gb, 2);
hold(gb, Gameboy.KEYMAP.LEFT, 30);
frames(gb, 30);
capture(gb, 'first_room_left');
privateCore(gb).saving(roomState);
frames(gb, 2);
hold(gb, Gameboy.KEYMAP.RIGHT, 30);
frames(gb, 30);
capture(gb, 'first_room_right');
privateCore(gb).saving(roomState);
frames(gb, 2);
tap(gb, Gameboy.KEYMAP.START, 180);
capture(gb, 'pause');

console.log('captured menus, pause, intro, and first-room gameplay branches');
