#!/usr/bin/env node
/*
 * Capture deterministic Game Boy APU register writes and per-frame channel
 * state.  The original ROM is an input and is never copied into the project.
 *
 * Dependency: npm install serverboy@0.0.7
 */
'use strict';

const fs = require('fs');
const path = require('path');
const Gameboy = require('serverboy');

if (process.argv.length !== 4) {
  console.error('usage: capture_audio.js ROM OUTPUT_DIR');
  process.exit(2);
}

const romPath = process.argv[2];
const outputDir = process.argv[3];
const musicDir = path.join(outputDir, 'music');
const sfxDir = path.join(outputDir, 'sfx');
const MUSIC_CAPTURE_FRAMES = 7200;
fs.mkdirSync(musicDir, {recursive: true});
fs.mkdirSync(sfxDir, {recursive: true});

function core(gb) {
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

function installAudioHooks(gb, writes, tracker) {
  const c = core(gb);
  const installed = [];
  for (let address = 0xff10; address <= 0xff3f; ++address) {
    const low = address & 0xff;
    const original = c.memoryWriter[address];
    if (typeof original !== 'function') continue;
    const wrapped = function(parent, writtenAddress, data) {
      writes.push({frame: tracker.frame, address: address, value: data & 0xff});
      original(parent, writtenAddress, data);
    };
    installed.push({address, low, original, originalHigh: c.memoryHighWriter[low], wrapped});
    c.memoryWriter[address] = wrapped;
    c.memoryHighWriter[low] = wrapped;
  }
  return function removeAudioHooks() {
    for (const item of installed) {
      if (c.memoryWriter[item.address] === item.wrapped) {
        c.memoryWriter[item.address] = item.original;
      }
      if (c.memoryHighWriter[item.low] === item.wrapped) {
        c.memoryHighWriter[item.low] = item.originalHigh;
      }
    }
  };
}

function channelSnapshot(c) {
  const memory = c.memory;
  return {
    pulse1: {
      active: Boolean(c.channel1Enabled),
      frequency: c.channel1frequency & 0x7ff,
      volume: c.channel1envelopeVolume & 0x0f,
      duty: (memory[0xff11] >> 6) & 3,
      sweep: memory[0xff10] & 0x7f
    },
    pulse2: {
      active: Boolean(c.channel2Enabled),
      frequency: c.channel2frequency & 0x7ff,
      volume: c.channel2envelopeVolume & 0x0f,
      duty: (memory[0xff16] >> 6) & 3
    },
    wave: {
      active: Boolean(c.channel3Enabled && c.channel3canPlay),
      frequency: c.channel3frequency & 0x7ff,
      volumeCode: (memory[0xff1c] >> 5) & 3,
      patternType: c.channel3patternType
    },
    noise: {
      active: Boolean(c.channel4Enabled),
      volume: c.channel4envelopeVolume & 0x0f,
      polynomial: memory[0xff22] & 0xff,
      shortLfsr: c.channel4BitRange === 0x7f
    }
  };
}

function trace(gb, frameCount, inputForFrame) {
  const c = core(gb);
  const writes = [];
  const tracker = {frame: 0};
  const removeHooks = installAudioHooks(gb, writes, tracker);
  const samples = [];
  const initial = channelSnapshot(c);
  const waveRam = Array.from(c.memory.slice(0xff30, 0xff40));
  for (let frame = 0; frame < frameCount; ++frame) {
    tracker.frame = frame;
    if (inputForFrame) inputForFrame(frame, gb);
    gb.doFrame();
    samples.push(channelSnapshot(c));
  }
  removeHooks();
  return {frameRate: 60, frameCount, initial, waveRam, writes, samples};
}

function saveJson(filename, value) {
  fs.writeFileSync(filename, JSON.stringify(value) + '\n');
}

function saveMusic(gb, name, frameCount) {
  const result = trace(gb, frameCount, null);
  result.name = name;
  result.kind = 'music';
  saveJson(path.join(musicDir, name + '.json'), result);
  console.log('music', name, result.writes.length, 'APU writes');
}

function restore(gb, savedState) {
  core(gb).saving(savedState);
}

function saveEffect(gb, name, savedState, frameCount, inputForFrame) {
  restore(gb, savedState);
  const baseline = trace(gb, frameCount, null);
  restore(gb, savedState);
  const action = trace(gb, frameCount, inputForFrame);
  saveJson(path.join(sfxDir, name + '.json'), {
    name,
    kind: 'effect-differential',
    baseline,
    action
  });
  console.log('effect', name, action.writes.length, 'action writes,',
              baseline.writes.length, 'baseline writes');
}

function oneKey(key, heldFrames) {
  return (frame, gb) => {
    if (frame < heldFrames) gb.pressKey(Gameboy.KEYMAP[key]);
  };
}

function twoKeys(first, second, heldFrames) {
  return (frame, gb) => {
    if (frame < heldFrames) {
      gb.pressKey(Gameboy.KEYMAP[first]);
      gb.pressKey(Gameboy.KEYMAP[second]);
    }
  };
}

const gb = new Gameboy();
gb.loadRom(fs.readFileSync(romPath));
frames(gb, 240);

/* The port currently begins on the mode-select screen. */
tap(gb, Gameboy.KEYMAP.START, 240);
const modeState = core(gb).saveState();
saveEffect(gb, 'menu_confirm', modeState, 90, oneKey('A', 3));
restore(gb, modeState);
saveMusic(gb, 'mode_select', MUSIC_CAPTURE_FRAMES);

restore(gb, modeState);
tap(gb, Gameboy.KEYMAP.A, 240);
const fileState = core(gb).saveState();
saveEffect(gb, 'file_confirm', fileState, 90, oneKey('A', 3));
restore(gb, fileState);
saveMusic(gb, 'file_select', MUSIC_CAPTURE_FRAMES);

restore(gb, fileState);
tap(gb, Gameboy.KEYMAP.A, 600);
const storyState = core(gb).saveState();
saveMusic(gb, 'opening_story', MUSIC_CAPTURE_FRAMES);

/* Advance the opening story to Level 1-1. */
restore(gb, storyState);
for (let i = 0; i < 44; ++i) tap(gb, Gameboy.KEYMAP.A, 150);
frames(gb, 60);
const room1State = core(gb).saveState();
saveMusic(gb, 'level1', MUSIC_CAPTURE_FRAMES);
saveEffect(gb, 'dig', room1State, 240, oneKey('A', 3));
saveEffect(gb, 'empty_grab', room1State, 240, oneKey('B', 110));

restore(gb, room1State);
tap(gb, Gameboy.KEYMAP.A, 300);
const undergroundState = core(gb).saveState();
saveEffect(gb, 'peek', undergroundState, 120, oneKey('B', 40));
saveEffect(gb, 'resurface', undergroundState, 240, oneKey('A', 3));

/* Follow the same deterministic Level 1 route used by the graphics tools. */
restore(gb, room1State);
tap(gb, Gameboy.KEYMAP.A, 300);
run(gb, [
  ['LEFT', 96], ['UP', 360], ['RIGHT', 32], ['UP', 160],
  ['A', 3], ['WAIT', 180], ['UP', 180], ['WAIT', 360],
  ['UP', 72], ['WAIT', 30], ['LEFT', 48], ['WAIT', 30],
  ['A', 3], ['WAIT', 300], ['RIGHT', 200], ['WAIT', 30],
  ['A', 3], ['WAIT', 300], ['UP', 96], ['WAIT', 30],
  ['RIGHT', 24], ['WAIT', 90], ['LEFT', 24], ['WAIT', 30],
  ['A', 3], ['WAIT', 300], ['LEFT', 200], ['WAIT', 30],
  ['A', 3], ['WAIT', 300], ['LEFT', 24], ['WAIT', 30],
  ['UP', 180], ['WAIT', 300], ['UP', 24], ['WAIT', 30],
  ['RIGHT', 24], ['WAIT', 30], ['A', 3], ['WAIT', 300],
  ['UP', 80], ['WAIT', 30], ['A', 3], ['WAIT', 300],
  ['RIGHT', 48], ['WAIT', 30], ['A', 3], ['WAIT', 300],
  ['UP', 80], ['WAIT', 30], ['A', 3], ['WAIT', 300],
  ['RIGHT', 72], ['WAIT', 30], ['A', 3], ['WAIT', 300],
  ['UP', 80], ['WAIT', 30], ['A', 3], ['WAIT', 300],
  ['UP', 180], ['WAIT', 600]
]);
const room4State = core(gb).saveState();
run(gb, [['UP', 24], ['WAIT', 30], ['LEFT', 24], ['WAIT', 30]]);
const ballReadyState = core(gb).saveState();
saveEffect(gb, 'ball_push', ballReadyState, 180, oneKey('LEFT', 30));
saveEffect(gb, 'ball_grab_charge', ballReadyState, 180, oneKey('B', 120));

restore(gb, ballReadyState);
hold(gb, Gameboy.KEYMAP.B, 96);
const chargedBallState = core(gb).saveState();
saveEffect(gb, 'ball_throw', chargedBallState, 180,
           twoKeys('B', 'RIGHT', 36));
saveEffect(gb, 'ball_pull', ballReadyState, 180,
           twoKeys('B', 'RIGHT', 72));
saveEffect(gb, 'ball_sink', ballReadyState, 300, oneKey('LEFT', 180));

/* Complete 1-4 and capture the two combat effects in live Level 1-5. */
restore(gb, room4State);
run(gb, [
  ['UP', 24], ['WAIT', 20], ['LEFT', 208], ['WAIT', 90],
  ['UP', 64], ['WAIT', 60], ['RIGHT', 160], ['WAIT', 90],
  ['UP', 96], ['WAIT', 90], ['LEFT', 128], ['WAIT', 30]
]);
hold(gb, Gameboy.KEYMAP.B, 96);
holdKeys(gb, [Gameboy.KEYMAP.B, Gameboy.KEYMAP.RIGHT], 36);
frames(gb, 120);
run(gb, [
  ['LEFT', 64], ['UP', 96], ['WAIT', 60],
  ['RIGHT', 32], ['WAIT', 30], ['A', 3], ['WAIT', 300],
  ['RIGHT', 64], ['WAIT', 30], ['A', 3], ['WAIT', 300],
  ['RIGHT', 192], ['WAIT', 600]
]);
const room5State = core(gb).saveState();
run(gb, [['RIGHT', 480], ['WAIT', 90], ['DOWN', 480], ['WAIT', 90]]);
const afterBall2State = core(gb).saveState();
saveEffect(gb, 'player_damage', afterBall2State, 420, oneKey('LEFT', 360));

restore(gb, afterBall2State);
run(gb, [['LEFT', 192], ['WAIT', 90]]);
const enemyHitSetup = core(gb).saveState();
saveEffect(gb, 'enemy_hit', enemyHitSetup, 360, oneKey('UP', 300));

saveJson(path.join(outputDir, 'manifest.json'), {
  frameRate: 60,
  music: ['mode_select', 'file_select', 'opening_story', 'level1'],
  effects: [
    'dig', 'peek', 'resurface', 'ball_push', 'ball_grab_charge',
    'ball_throw', 'ball_sink', 'enemy_hit'
  ],
  silentActions: [
    'menu_confirm', 'file_confirm', 'empty_grab', 'ball_pull',
    'player_damage'
  ],
  note: 'APU observations only; no ROM data is stored in these captures.'
});

console.log('captured four songs; eight effects contain action-specific APU data');
