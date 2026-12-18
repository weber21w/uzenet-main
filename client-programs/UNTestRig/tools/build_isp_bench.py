#!/usr/bin/env python3
"""Build an ISP-only, storage-disabled transport rig as one padded UZE."""
import argparse
import hashlib
import ipaddress
import json
import re
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]
TAIL = 61952 + 512 + 4*1024*1024 + 512


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--uzebox', type=Path, required=True)
    p.add_argument('--cc', default='avr-gcc')
    p.add_argument('--bulk-block', type=int, choices=(128, 192, 1024, 4096), default=1024)
    p.add_argument('--fast-baud', action='store_true', help='Add isolated 298295-baud experiment (128/192/4096-byte maximum blocks)')
    p.add_argument('--fast-crc', action='store_true', help='Compare cheaper equivalent CRC32 loop with --fast-baud')
    p.add_argument('--timing-fix', action='store_true', help='Check null-mixer budgets and disable link relaxation (requires --fast-crc)')
    p.add_argument('--timing-guard', action='store_true', help='Keep only video-core CALL encodings fixed (requires --fast-crc)')
    p.add_argument('--build-dir', help='Single directory name below UNTestRig for a separate compiler comparison')
    p.add_argument('--video-control',action='store_true',help='Add bench-only 8/128-line hold API (requires --timing-guard)')
    p.add_argument('--inline-mixer',action='store_true',help='Exercise four active audio channels and allow 224 lines (requires --video-control)')
    p.add_argument('--cached-reads',action='store_true',help='Reuse advertised socket byte count between bounded reads (inline bench only)')
    p.add_argument('--read-window',action='store_true',help='Compare 128/160/192-byte reads on one ESP boot (requires cached 192-byte inline profile)')
    p.add_argument('--endpoint-client',action='store_true',help='Qualify tagged requests, retries and HSYNC TX (requires cached inline profile)')
    p.add_argument('--flow-control',action='store_true',help='Force mid-frame ISR PA7 pauses (requires --endpoint-client)')
    p.add_argument('--game-client',action='store_true',help='Local Room/UDP game workload (requires --flow-control)')
    p.add_argument('--stage-diagnostics',action='store_true',help='Collect ESP service stage pages (requires --game-client)')
    p.add_argument('--mac-profile',action='store_true',help='Collect additive paired MAC page7 (requires600-frame staged bench and separate build directory)')
    p.add_argument('--paced-messages',action='store_true',help='Use OOB flag and bounded STATUS polling; requires --messages')
    p.add_argument('--overlap-messages',action='store_true',help='Queue optional message before the existing frame wait; requires paced messages and separate build')
    p.add_argument('--coalesce-stream',action='store_true',help='Combine input/consumption uploads and confirm the final receipt; requires --input-stream')
    p.add_argument('--input-stream',action='store_true',help='Isolated duplex input stream with client two-frame delay; no messages')
    p.add_argument('--messages',action='store_true',help='Two-way128-byte message/backpressure exercise; requires stack profile')
    p.add_argument('--stack-profile',action='store_true',help='Collect worker stack page7 in a separate staged bench')
    p.add_argument('--game-frames',type=int,choices=(600,18000),default=600,help='Isolated game measurement length')
    p.add_argument('--room-host',default='192.168.0.10',help='IPv4 address of the temporary Room server (game bench only)')
    a = p.parse_args()
    a.room_host=str(ipaddress.IPv4Address(a.room_host))
    if a.coalesce_stream and not a.input_stream:p.error('--coalesce-stream requires --input-stream')
    if a.input_stream and (a.messages or not (a.stack_profile and a.build_dir)):
        p.error('--input-stream requires a separate stack profile without messages')
    if a.overlap_messages and not (a.paced_messages and a.build_dir):p.error('--overlap-messages requires --paced-messages and a separate --build-dir')
    if a.paced_messages and not a.messages:p.error('--paced-messages requires --messages')
    if a.messages and not a.stack_profile:p.error('--messages requires --stack-profile')
    if a.stack_profile and (a.mac_profile or not (a.stage_diagnostics and a.build_dir)):
        p.error('--stack-profile needs staged diagnostics and a separate build; cannot combine with MAC benchmark')
    if a.mac_profile and not (a.stage_diagnostics and a.build_dir and a.game_frames==600):
        p.error('--mac-profile requires --stage-diagnostics, --build-dir and600 frames')
    if a.game_frames!=600 and not (a.stage_diagnostics and a.build_dir):
        p.error('Long game measurement requires --stage-diagnostics and a separate --build-dir')
    if a.room_host!='192.168.0.10' and not (a.game_client and a.build_dir):
        p.error('A different Room host requires --game-client and a separate --build-dir')
    if a.stage_diagnostics and not a.game_client:p.error('--stage-diagnostics requires --game-client')
    if a.game_client and not a.flow_control:p.error('--game-client requires --flow-control')
    if a.flow_control and not a.endpoint_client:p.error('--flow-control requires --endpoint-client')
    if a.endpoint_client and (not a.cached_reads or a.read_window):p.error('--endpoint-client requires --cached-reads without --read-window')
    if a.read_window and (not a.cached_reads or a.bulk_block!=192):p.error('--read-window requires --cached-reads --bulk-block 192')
    if a.bulk_block==192 and not a.read_window:p.error('--bulk-block 192 requires --read-window')
    if a.cached_reads and (not a.inline_mixer or (a.bulk_block!=128 and not a.read_window)):p.error('--cached-reads requires an inline bounded-read profile')
    if a.video_control and not a.timing_guard:p.error('--video-control requires --timing-guard')
    if a.inline_mixer and not a.video_control:p.error('--inline-mixer requires --video-control')
    if a.build_dir and not re.fullmatch(r'bench-[a-z0-9-]+',a.build_dir):
        p.error('--build-dir must be one bench-* directory name')
    if a.timing_guard and a.timing_fix:
        p.error('Choose one timing experiment')
    timing = a.timing_fix or a.timing_guard
    if a.bulk_block in (128,192) and not a.inline_mixer:
        p.error('128/192-byte requests require the isolated inline-mixer profile')
    if a.fast_baud and a.bulk_block not in (128,192,4096):
        p.error('--fast-baud requires --bulk-block 128, 192 or 4096')
    if a.fast_crc and not a.fast_baud:
        p.error('--fast-crc requires --fast-baud')
    if timing and not a.fast_crc:
        p.error('Timing experiments require --fast-crc')
    out = ROOT/('bench-inline-game-credit' if a.game_client else 'bench-inline-flow' if a.flow_control else 'bench-inline-endpoint' if a.endpoint_client else 'bench-inline-window' if a.read_window else 'bench-inline-cached-fixed' if a.cached_reads else 'bench-isp-inline' if a.inline_mixer else 'bench-isp-video' if a.video_control else 'bench-isp-timing-guard' if a.timing_guard else 'bench-isp-timing' if a.timing_fix else 'bench-isp-crc' if a.fast_crc else 'bench-isp-fast' if a.fast_baud else 'bench-isp' if a.bulk_block == 1024 else 'bench-isp-4k')
    if a.build_dir:
        out = ROOT/a.build_dir
    elif a.stage_diagnostics:
        out = ROOT/'bench-inline-game-profile'
    out.mkdir(exist_ok=True)
    for name in ('UN_TEST.UZE','SHA256SUMS.txt','build-manifest.json'):
        (out/name).unlink(missing_ok=True)
    # Always rebuild: make does not track changed -D options/toolchains.
    subprocess.run(['make', '-s', '-f', '../default/Makefile', 'clean'], cwd=out, check=True)
    subprocess.run(['make', '-s', '-f', '../default/Makefile',
                    f'UZEBOX_ROOT={a.uzebox.resolve()}', f'CC={a.cc}', 'TIMING=legacy',
                    f'EXTRA_OPTIONS=-DRIG_ISP_BENCH=1 -DRIG_BULK_BLOCK_MAX={a.bulk_block}'+(' -DRIG_BENCH_STREAM_COALESCE=1' if a.coalesce_stream else '')+(' -DRIG_BENCH_INPUT_STREAM=1 -DUN_MINIMAL_STREAM_EXTENSIONS=1' if a.input_stream else '')+(' -DRIG_BENCH_MAC_PROFILE=1' if a.mac_profile else '')+(' -DRIG_BENCH_STACK_PROFILE=1' if a.stack_profile else '')+(' -DRIG_BENCH_MESSAGES=1' if a.messages else '')+(' -DRIG_BENCH_MESSAGE_PACING=1' if a.paced_messages else '')+(' -DRIG_BENCH_MESSAGE_OVERLAP=1' if a.overlap_messages else '')+(' -DRIG_BENCH_ROOM_HOST=\\\"'+a.room_host+'\\\"' if a.game_client else '')+(' -DRIG_BENCH_DIAG_STAGES=1' if a.stage_diagnostics else '')+(f' -DRIG_BENCH_GAME=1 -DRIG_GAME_FRAMES={a.game_frames}' if a.game_client else '')+(' -DRIG_BENCH_FLOW=1 -DUART3_PA7_FLOW=1 -DAUDIO_OUT_HSYNC_CYCLES=226 -DAUDIO_OUT_VSYNC_CYCLES=226' if a.flow_control else '')+(' -DRIG_BENCH_ENDPOINT=1' if a.endpoint_client else '')+(' -DRIG_BENCH_READ_WINDOW=1' if a.read_window else '')+(' -DRIG_BENCH_CACHED_READS=1' if a.cached_reads else '')+(' -DRIG_BENCH_FAST=1' if a.fast_baud else '')+(' -DRIG_BENCH_CRC=1' if a.fast_crc else '')+(' -DRIG_BENCH_TIMING=1 -DNULL_MIXER_SYNC0_WAIT=56 -DAUDIO_OUT_VSYNC_CYCLES=143' if timing and not a.inline_mixer else '')+(' -DRIG_BENCH_TIMING_GUARD=1 -DRIG_GUARD_SYNC_CALLS=1' if a.timing_guard else '')+(' -DRIG_BENCH_VIDEO=1' if a.video_control else '')+(' -DRIG_BENCH_INLINE=1 -DMIXER_WAVES=\\\"rig_wave.inc\\\"' if a.inline_mixer else ''),
                    'RIG_MIXER=MIXER_TYPE_INLINE' if a.inline_mixer else 'RIG_MIXER=MIXER_TYPE_NULL',
                    'EXTRA_LDFLAGS=-Wl,--no-relax' if a.timing_fix else 'EXTRA_LDFLAGS=',
                    'UN_TEST.hex'], cwd=out, check=True)
    if timing:
        subprocess.run(['python3', str(ROOT/'tools/verify_null_timing.py'), str(out/'UN_TEST.elf')]+(['--inline'] if a.inline_mixer else [])+(['--flow'] if a.flow_control else []), check=True)
    packrom = out/'packrom'
    source = a.uzebox/'tools/packrom/packrom.cpp'
    if not packrom.exists() or source.stat().st_mtime > packrom.stat().st_mtime:
        subprocess.run(['g++', '-O2', str(source), '-o', str(packrom)], check=True)
    # Runtime file layout stays compatible, but this bench build never opens
    # or writes the card. Intermediate dependency file is not deployed.
    (out/'staging.bin').write_bytes(b'\xff'*TAIL)
    (out/'gameinfo.properties').write_text(
        'name=UNTestRig ISP bench\ndesc=Transport tests; SD updates disabled\n'
        'author=Uzebox development\nyear=2026\ndependency=staging.bin\n')
    subprocess.run([str(packrom), 'UN_TEST.hex', 'UN_TEST.UZE', 'gameinfo.properties'], cwd=out, check=True)
    rom = out/'UN_TEST.UZE'
    assert rom.stat().st_size == 4319232
    (out/'SHA256SUMS.txt').write_text(f'{hashlib.sha256(rom.read_bytes()).hexdigest()}  UN_TEST.UZE\n')
    (out/'build-manifest.json').write_text(json.dumps(dict(
        compiler=subprocess.check_output([a.cc,'--version'],text=True).splitlines()[0],
        arguments=vars(a)|{'uzebox':str(a.uzebox)},
        program_bytes=int.from_bytes(rom.read_bytes()[8:12],'little'),
        uze_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),
        elf_sha256=hashlib.sha256((out/'UN_TEST.elf').read_bytes()).hexdigest()),indent=2)+'\n')
    print(rom)


if __name__ == '__main__':
    main()
