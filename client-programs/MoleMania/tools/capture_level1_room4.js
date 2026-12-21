#!/usr/bin/env node
/* Capture Level 1-2 through the live Level 1-5 room for native conversion. */
'use strict';

const fs = require('fs');
const path = require('path');
const Gameboy = require('serverboy');

if (process.argv.length !== 4) {
  console.error('usage: capture_level1_room4.js ROM OUTPUT_DIR');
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

function frames(gb, count) {
  for (let i = 0; i < count; ++i) gb.doFrame();
}

function hold(gb, key, count) {
  for (let i = 0; i < count; ++i) {
    gb.pressKey(key);
    gb.doFrame();
  }
}

function holdKeys(gb, keys, count) {
  for (let i = 0; i < count; ++i) {
    for (const key of keys) gb.pressKey(key);
    gb.doFrame();
  }
}

function tap(gb, key, settle = 60) {
  hold(gb, key, 3);
  frames(gb, settle);
}

function run(gb, operations) {
  for (const [key, count] of operations) {
    if (key === 'WAIT') frames(gb, count);
    else hold(gb, Gameboy.KEYMAP[key], count);
  }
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
    cgb: core.cGBC
  }, null, 2) + '\n');
}

const gb = new Gameboy();
gb.loadRom(fs.readFileSync(romPath));
frames(gb, 240);
tap(gb, Gameboy.KEYMAP.START, 240);
tap(gb, Gameboy.KEYMAP.A, 240);
tap(gb, Gameboy.KEYMAP.A, 600);
for (let i = 0; i < 44; ++i) tap(gb, Gameboy.KEYMAP.A, 150);
frames(gb, 60);

/* 1-1: tunnel around the center rock and use the upper-left exit gap. */
tap(gb, Gameboy.KEYMAP.A, 300);
run(gb, [
  ['LEFT', 96], ['UP', 360], ['RIGHT', 32], ['UP', 160],
  ['A', 3], ['WAIT', 180], ['UP', 180], ['WAIT', 360]
]);
capture(gb, 'room2_start');

/* 1-2: surface points 1 -> 2 -> 3 -> 4, collecting the heart. */
run(gb, [
  ['UP', 72], ['WAIT', 30], ['LEFT', 48], ['WAIT', 30],
  ['A', 3], ['WAIT', 300]
]);
capture(gb, 'room2_below_1');
run(gb, [
  ['RIGHT', 200], ['WAIT', 30], ['A', 3], ['WAIT', 300]
]);
capture(gb, 'room2_above_2');
run(gb, [
  ['UP', 96], ['WAIT', 30], ['RIGHT', 24], ['WAIT', 90],
  ['LEFT', 24], ['WAIT', 30], ['A', 3], ['WAIT', 300],
  ['LEFT', 200], ['WAIT', 30], ['A', 3], ['WAIT', 300]
]);
capture(gb, 'room2_above_4');
run(gb, [
  ['LEFT', 24], ['WAIT', 30], ['UP', 180], ['WAIT', 300]
]);
capture(gb, 'room3_start');

/* 1-3: the three above/below zigzags leading north. */
run(gb, [
  ['UP', 24], ['WAIT', 30], ['RIGHT', 24], ['WAIT', 30],
  ['A', 3], ['WAIT', 300]
]);
capture(gb, 'room3_below_1');
run(gb, [
  ['UP', 80], ['WAIT', 30], ['A', 3], ['WAIT', 300]
]);
capture(gb, 'room3_above_2');
run(gb, [
  ['RIGHT', 48], ['WAIT', 30], ['A', 3], ['WAIT', 300],
  ['UP', 80], ['WAIT', 30], ['A', 3], ['WAIT', 300],
  ['RIGHT', 72], ['WAIT', 30], ['A', 3], ['WAIT', 300],
  ['UP', 80], ['WAIT', 30], ['A', 3], ['WAIT', 300],
  ['UP', 180], ['WAIT', 600]
]);
capture(gb, 'room4_start');
let room4State = privateCore(gb).saveState();

/* Stand directly right of the lower ball. */
run(gb, [['UP', 24], ['WAIT', 30], ['LEFT', 24], ['WAIT', 30]]);
capture(gb, 'room4_ball_ready');
let ballReadyState = privateCore(gb).saveState();

hold(gb, Gameboy.KEYMAP.LEFT, 24);
capture(gb, 'room4_ball_push_1');
hold(gb, Gameboy.KEYMAP.LEFT, 160);
frames(gb, 300);
capture(gb, 'room4_ball_sink_reset');

privateCore(gb).saving(ballReadyState);
frames(gb, 2);
hold(gb, Gameboy.KEYMAP.B, 1);
capture(gb, 'room4_ball_grab_early');
hold(gb, Gameboy.KEYMAP.B, 31);
capture(gb, 'room4_ball_grab_hold');
hold(gb, Gameboy.KEYMAP.B, 64);
capture(gb, 'room4_ball_charged');
holdKeys(gb, [Gameboy.KEYMAP.B, Gameboy.KEYMAP.RIGHT], 36);
frames(gb, 120);
capture(gb, 'room4_ball_flip_right');

privateCore(gb).saving(ballReadyState);
frames(gb, 2);
holdKeys(gb, [Gameboy.KEYMAP.B, Gameboy.KEYMAP.RIGHT], 72);
capture(gb, 'room4_ball_pull');
frames(gb, 90);
capture(gb, 'room4_ball_pull_release');

privateCore(gb).saving(room4State);
ballReadyState = null;
frames(gb, 2);
room4State = null;

/* Complete 1-4: clear three balls, tunnel under the fourth, and exit east. */
run(gb, [
  ['UP', 24], ['WAIT', 20], ['LEFT', 208], ['WAIT', 90]
]);
capture(gb, 'room4_route_after_ball1');
let afterBall1State = privateCore(gb).saveState();
run(gb, [['LEFT', 64], ['WAIT', 30], ['A', 3], ['WAIT', 300]]);
capture(gb, 'room4_route_fixed_hole_under');
privateCore(gb).saving(afterBall1State);
afterBall1State = null;
frames(gb, 2);
run(gb, [
  ['UP', 64], ['WAIT', 60], ['RIGHT', 160], ['WAIT', 90],
  ['UP', 96], ['WAIT', 90], ['LEFT', 128], ['WAIT', 30]
]);
hold(gb, Gameboy.KEYMAP.B, 96);
holdKeys(gb, [Gameboy.KEYMAP.B, Gameboy.KEYMAP.RIGHT], 36);
frames(gb, 120);
run(gb, [['LEFT', 64], ['UP', 96], ['WAIT', 60],
         ['RIGHT', 32], ['WAIT', 30], ['A', 3], ['WAIT', 300]]);
capture(gb, 'room4_route_top_under');
run(gb, [['RIGHT', 64], ['WAIT', 30], ['A', 3], ['WAIT', 300]]);
capture(gb, 'room4_route_after_ball4');
run(gb, [['RIGHT', 192], ['WAIT', 600]]);
capture(gb, 'room5_start');
let room5State = privateCore(gb).saveState();

/* Capture the first four patrol poses at deterministic 15-frame intervals. */
for (let i = 1; i <= 6; ++i) {
  frames(gb, 15);
  capture(gb, 'room5_idle_' + String(i * 15).padStart(3, '0'));
}

/* Enter the fixed upper-left hole to expose Level 1-5's tunnel layer. */
privateCore(gb).saving(room5State);
frames(gb, 2);
run(gb, [['RIGHT', 56], ['WAIT', 30], ['A', 3], ['WAIT', 300]]);
capture(gb, 'room5_under_start');
hold(gb, Gameboy.KEYMAP.B, 24);
capture(gb, 'room5_under_peek');

/* The lower-left tile is A2's south exit. Place Muddy there in the capture
 * state so later-room asset extraction does not depend on enemy timing. */
privateCore(gb).saving(room5State);
room5State = null;
frames(gb, 2);
privateCore(gb).memory[0xc223] = 128;
privateCore(gb).memory[0xc227] = 24;
frames(gb, 60);
hold(gb, Gameboy.KEYMAP.DOWN, 180);
frames(gb, 600);
capture(gb, 'room6_start');
let room6State = privateCore(gb).saveState();

for (let i = 1; i <= 6; ++i) {
  frames(gb, 15);
  capture(gb, 'room6_idle_' + String(i * 15).padStart(3, '0'));
}

/* Enter B2 and expose its connected tunnel layer. */
privateCore(gb).saving(room6State);
frames(gb, 2);
run(gb, [['DOWN', 48], ['WAIT', 30], ['A', 3], ['WAIT', 300]]);
capture(gb, 'room6_under_start');
hold(gb, Gameboy.KEYMAP.B, 24);
capture(gb, 'room6_under_peek');

fs.writeFileSync(path.join(outputDir, 'level1_seed_state.json'),
                 JSON.stringify(room6State));
room6State = null;

console.log('captured Level 1-2 through Level 1-6 and saved the all-room seed state');
