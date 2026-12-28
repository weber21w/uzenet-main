#!/usr/bin/env python3
"""Decode rev-2 MAME 0.242 INP and capture independent arcade RAM checkpoints.

Reference: mamedev/mame tag mame0242, src/emu/ioport.cpp record_frame/port.
This driver has four digital ports, sorted DSWA, DSWB, IN0, IN1. Other
drivers, INP versions, or emulator versions require a separate format check.
These checkpoints are a reference, not a claim of Uzebox replay parity.
"""
import argparse
from collections import Counter
import gzip
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import zlib

FRAME = struct.Struct('<iqI8I')
STATE_HEADER = struct.Struct('<Iiq')
STATE_SIZE = STATE_HEADER.size + 8192
PORTS = ('DSWA', 'DSWB', 'IN0', 'IN1')
CONTROLS = {
    'IN0': ('P1 Up', 'P1 Right', 'P1 Down', 'P1 Left',
            'P2 Up', 'P2 Right', 'P2 Down', 'P2 Left'),
    'IN1': ('P1 Pump', 'P2 Pump', 'Start 1', 'Start 2',
            'Coin 1', 'Coin 2', 'Service', None),
}
ROOT = Path(__file__).resolve().parents[2]


def sha(data):
    return hashlib.sha256(data).hexdigest()


def decode(movie):
    data = movie.read_bytes()
    if len(data) < 64 or data[:8] != b'MAMEINP\0':
        raise ValueError('Expected a MAME INP header')
    if data[16:20] != b'\x03\0\0\0':
        raise ValueError('Only INP 3.0 is supported')
    system = data[20:32].split(b'\0')[0].decode('ascii')
    version = data[32:64].split(b'\0')[0].decode('ascii')
    if system != 'digdug' or not version.startswith('MAME 0.242 '):
        raise ValueError(f'Expected digdug / MAME 0.242, got {system} / {version}')
    stream = zlib.decompressobj()
    raw = stream.decompress(data[64:]) + stream.flush()
    if not stream.eof or stream.unused_data or len(raw) % FRAME.size or not raw:
        raise ValueError('Truncated, trailing, or misaligned compressed input stream')
    times = []
    runs = []
    counts = Counter()
    first = {}
    dips = set()
    for frame, row in enumerate(FRAME.iter_unpack(raw)):
        seconds, attoseconds, speed, *ports = row
        if seconds < 0 or not 0 <= attoseconds < 10**18:
            raise ValueError(f'Invalid timestamp at input frame {frame}')
        now = seconds * 10**18 + attoseconds
        if times and now <= times[-1]:
            raise ValueError('Non-increasing input timestamps')
        times.append(now)
        values = dict(zip(PORTS, zip(ports[::2], ports[1::2])))
        if any(default > 255 or digital > 255 for default, digital in values.values()):
            raise ValueError('Unexpected port width')
        dips.add(tuple(default ^ digital for default, digital in list(values.values())[:2]))
        pressed = []
        for tag, names in CONTROLS.items():
            default, digital = values[tag]
            if default != 255 or digital & (128 if tag == 'IN1' else 0):
                raise ValueError(f'Unexpected controller defaults/bits at frame {frame}')
            pressed.extend(name for bit, name in enumerate(names)
                           if name and digital & (1 << bit))
        for name in pressed:
            counts[name] += 1
            first.setdefault(name, frame)
        port_bytes = list(ports)
        if runs and runs[-1]['ports'] == port_bytes:
            runs[-1]['frames'] += 1
        else:
            runs.append(dict(start_frame=frame, frames=1, pressed=pressed, ports=port_bytes))
    intervals = Counter(b - a for a, b in zip(times, times[1:]))
    report = dict(source=str(movie), source_sha256=sha(data), system=system,
                  emulator=version, inp_version='3.0', frames=len(times),
                  start_attoseconds=times[0], last_attoseconds=times[-1],
                  duration_seconds=(times[-1] - times[0]) / 1e18,
                  frame_intervals_attoseconds={str(k): v for k, v in intervals.items()},
                  dip_bytes=[dict(zip(PORTS[:2], values)) for values in sorted(dips)],
                  pressed_frame_counts=dict(counts), first_pressed_frame=first,
                  input_runs=len(runs), uzebox_parity_verified=False)
    # Confirm the run export preserves every port byte, including DIP settings.
    expanded = [run['ports'] for run in runs for _ in range(run['frames'])]
    assert expanded == [list(row[3:]) for row in FRAME.iter_unpack(raw)]
    return report, dict(source_sha256=sha(data), port_order=list(PORTS),
                        port_format='alternating uint32 default, digital; effective=default XOR digital',
                        frame_times_attoseconds=times, runs=runs)


def capture(mame, movie, rompath, timeout, expected_frames, debugger=None):
    with tempfile.TemporaryDirectory(prefix='digdug-mame-reference-') as temp:
        work = Path(temp)
        state = work / 'state.bin'
        script = work / 'capture.lua'
        script.write_text('''local f = assert(io.open(%s, 'wb'))
local m = manager.machine
local mem = m.devices[':maincpu'].spaces['program']
local n = 0
emu.register_frame(function()
  if not f then return end
  local t = m.time
  f:write(string.pack('<I4i4i8', n, t.seconds, t.attoseconds))
  f:write(mem:read_range(0x8000, 0x9fff, 8))
  n = n + 1
  if n == %d then
    f:close()
    f = nil
    print('DIGDUG_CAPTURE_FRAMES=' .. n)
  end
end)
''' % (json.dumps(str(state)), expected_frames))
        command = [str(mame), 'digdug', '-noreadconfig', '-nowriteconfig',
                   '-homepath', temp, '-cfg_directory', str(work / 'cfg'),
                   '-nvram_directory', str(work / 'nvram'), '-nonvram_save',
                   '-rompath', str(rompath), '-input_directory', str(movie.parent),
                   '-playback', movie.name, '-exit_after_playback', '-video', 'none',
                   '-sound', 'none', '-nothrottle', '-skip_gameinfo', '-noplugins',
                   '-autoboot_delay', '0', '-autoboot_script', str(script)]
        if debugger:
            command = [str(debugger), '--return-child-result', '-q', '-batch',
                       '-ex', 'run', '-ex', 'thread apply all bt', '--args', *command]
        env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
        result = subprocess.run(command, env=env, cwd=temp, capture_output=True,
                                text=True, timeout=timeout, start_new_session=True)
        log = result.stdout + result.stderr
        if result.returncode or 'Out of sync' in log or 'LUA ERROR' in log or 'received signal' in log:
            raise RuntimeError(f'MAME exit status {result.returncode}:\n' + log)
        count = re.search(r'Total playback frames: (\d+)', log)
        if not count or 'Exiting MAME now...' not in log or not state.exists():
            raise RuntimeError('Playback did not finish normally:\n' + log)
        raw = state.read_bytes()
        frames = int(count[1])
        if len(raw) != frames * STATE_SIZE or f'DIGDUG_CAPTURE_FRAMES={frames}\n' not in log:
            raise RuntimeError('Capture did not cover every playback frame:\n' + log)
        return raw, log


def summarize(raw):
    checkpoints = []
    previous = None
    for i in range(len(raw) // STATE_SIZE):
        frame, seconds, attoseconds = STATE_HEADER.unpack_from(raw, i * STATE_SIZE)
        if frame != i:
            raise ValueError('Non-contiguous checkpoint frames')
        ram = raw[i * STATE_SIZE + 16:(i + 1) * STATE_SIZE]
        def read(address):
            return ram[address - 0x8000]
        # Keep raw values: power-on RAM test and attract screens also use them.
        key = (read(0x8400), read(0x840d), read(0x840a))
        if key != previous or i % 60 == 0 or i == len(raw) // STATE_SIZE - 1:
            score_bytes = [read(a) for a in range(0x8414, 0x8417)]
            valid_bcd = all((b & 15) < 10 and (b >> 4) < 10 for b in score_bytes)
            score = sum(((b >> 4) * 10 + (b & 15)) * 100**j
                        for j, b in enumerate(score_bytes)) if valid_bcd else None
            checkpoints.append(dict(capture_frame=i, seconds=seconds,
                                    attoseconds=attoseconds, mode=key[0],
                                    round=key[1], reserves=key[2], score=score,
                                    player_x=read(0x98a2), player_y=read(0x98a3),
                                    ram_sha256=sha(ram)))
        previous = key
    return checkpoints


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('movie', type=Path)
    parser.add_argument('--mame', type=Path, default=Path('/usr/games/mame'))
    parser.add_argument('--rompath', type=Path, default=ROOT / 'assets')
    parser.add_argument('--output-dir', type=Path, required=True)
    parser.add_argument('--timeout', type=int, default=120)
    parser.add_argument('--debugger', type=Path, help='Optional GDB wrapper; child exit status and signal failures are checked')
    args = parser.parse_args()
    args.mame = args.mame.resolve()
    movie = args.movie.resolve()
    report, inputs = decode(movie)
    help_text = subprocess.run([str(args.mame), '-help'], capture_output=True,
                               text=True, check=True, timeout=10).stdout
    if report['emulator'].replace('MAME ', 'MAME v') not in help_text:
        raise ValueError('Installed emulator does not match recorded MAME version')
    audit = subprocess.run([str(args.mame), '-noreadconfig', '-rompath',
                            str(args.rompath.resolve()), '-verifyroms', 'digdug'],
                           capture_output=True, text=True, timeout=30)
    if audit.returncode:
        raise RuntimeError(audit.stdout + audit.stderr)
    raw, log = capture(args.mame, movie, args.rompath.resolve(), args.timeout, report['frames'], args.debugger)
    second, second_log = capture(args.mame, movie, args.rompath.resolve(), args.timeout, report['frames'], args.debugger)
    if raw != second:
        raise ValueError('Independent playback captures diverged')
    if len(raw) // STATE_SIZE != report['frames']:
        raise ValueError('Decoded input and playback frame counts differ')
    offsets = set()
    for i, input_time in enumerate(inputs['frame_times_attoseconds']):
        frame, seconds, attoseconds = STATE_HEADER.unpack_from(raw, i * STATE_SIZE)
        offsets.add(seconds * 10**18 + attoseconds - input_time)
    if len(offsets) != 1:
        raise ValueError('Capture/input timestamp offset changed during playback')
    checkpoints = summarize(raw)
    report.update(reference_playback_verified=True, deterministic_passes=2,
                  mame_sha256=sha(args.mame.read_bytes()),
                  reference_debugger=str(args.debugger.resolve()) if args.debugger else None,
                  reference_ram_sha256=sha(raw), capture_frames=len(raw) // STATE_SIZE,
                  capture_after_input_attoseconds=offsets.pop(),
                  capture_format=dict(record_bytes=STATE_SIZE, header='<uint32 frame, int32 seconds, int64 attoseconds',
                                      ram_start=0x8000, ram_bytes=8192,
                                      phase='MAME register_frame, end of frame; input timestamps retained separately'),
                  final_checkpoint=checkpoints[-1],
                  checkpoint_alignment='Not yet mapped to Uzebox arcade logical ticks')
    out = args.output_dir
    out.mkdir(parents=True, exist_ok=True)
    for name, value in [('inspection.json', report), ('inputs.json', inputs),
                        ('checkpoints.json', checkpoints)]:
        (out / name).write_text(json.dumps(value, indent=2) + '\n')
    (out / 'reference-ram.bin.gz').write_bytes(gzip.compress(raw, mtime=0))
    (out / 'playback-1.log').write_text(log)
    (out / 'playback-2.log').write_text(second_log)
    (out / 'rom-audit.log').write_text(audit.stdout + audit.stderr)
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
