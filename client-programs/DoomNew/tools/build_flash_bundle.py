#!/usr/bin/env python3
"""Build launcher + offline/wired and Uzenet variants of six maps in one UZE.

Only maps whose BSP nodes and segs fit in AVR flash are bundled.
SPI-resident geometry stalls on every read while the ADPCM mixer runs.

Run with the AVR toolchain on PATH (e.g. through make flash-bundle in WSL).
The catalog build directory is never cleaned or reused.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import zlib

import gen_episode_bundle as gen

ROOT = Path(__file__).resolve().parents[1]
UZEBOX_ROOT = Path(os.environ.get('UZEBOX_ROOT', str(
    ROOT.parents[1] if (ROOT.parents[1] / 'kernel').is_dir()
    else ROOT.parents[2] / 'uzebox-master'))).resolve()
RECORD = 61952
HEADER = 512
LIMIT = 61440
# maps x frames x 192 bytes must fit 0x5c00..0xafff (21,504 bytes) in SPI bank 0.
PREVIEW_FRAMES = 14
LEVELS = ('E1M1', 'MAP01', 'MAP07', 'MAP32', 'GDM03', 'DW501')
ROM_COUNT = 1 + 2 * len(LEVELS)
DIRECT_MAPS = ('MAP01', 'MAP32')


def level_geometry(code):
    if code in DIRECT_MAPS:
        return direct_geometry(code)
    support = f'doom_{code.lower()}_support.bin'
    return gen.parse_level(ROOT / f'maps/doom_map_{code.lower()}.h', ROOT / 'data' / support, 0)


def write_changed(path: Path, data: bytes):
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists() or path.read_bytes() != data:
        path.write_bytes(data)


def direct_geometry(code):
    """Adapt the existing direct-profile MAP01 header for the preview baker."""
    t = (ROOT / f'maps/doom_map_{code.lower()}.h').read_text()
    vertices = [gen.decode_packed_vertex(r) for r in gen.rows(t, 'doom_vertices', 3)]
    segs = gen.rows(t, 'doom_segs', 5)
    profiles = gen.rows(t, 'doom_seg_profiles', 3)
    floors = gen.nums(gen.find_arrays(t, 'doom_ss_floor')[0][1])
    ceilings = gen.nums(gen.find_arrays(t, 'doom_ss_ceil')[0][1])
    owners = [None] * len(segs)
    for ss, (word,) in enumerate(gen.rows(t, 'doom_ssectors', 1)):
        first, count = word & 2047, word >> 11
        for si in range(first, first + count):
            if si >= len(segs) or owners[si] is not None:
                raise ValueError('MAP01 subsector ranges overlap or overflow')
            owners[si] = ss
    if None in owners:
        raise ValueError('MAP01 contains orphan segs')
    raw = bytearray()
    for si, r in enumerate(segs):
        v1, v2 = gen.decode_seg_pair(r)
        if max(v1, v2) >= len(vertices):
            raise ValueError('MAP01 seg vertex out of range')
        ss = owners[si]
        bf, bc, _ = profiles[r[3]]
        raw += struct.pack('<HHbbbbBBBBBB', v1, v2, gen.s8(floors[ss]),
                           gen.s8(ceilings[ss]), gen.s8(bf), gen.s8(bc),
                           r[4] & 15, 0, 0, 0, 0, 0)
    nodes = bytearray()
    for x, y, dx, dy, a, b, c in gen.rows(t, 'doom_nodes', 7):
        packed = a | b << 8 | c << 16
        def child(n):
            return (0x8000 | (n & 511)) if n & 512 else n
        nodes += struct.pack('<hhhhHH', x, y, dx, dy,
                             child(packed & 1023), child((packed >> 10) & 1023))
    return {'data': {
        'vertices': b''.join(struct.pack('<hh', *v) for v in vertices),
        'segs': bytes(raw), 'nodes': bytes(nodes),
        'ssectors': b''.join(struct.pack('<H', w) for w, in gen.rows(t, 'doom_ssectors', 1)),
        'ss_floor': bytes(v & 255 for v in floors)},
        'meta': {'center_x': gen.macro(t, 'DOOM_MAP_CENTER_X'),
                 'center_y': gen.macro(t, 'DOOM_MAP_CENTER_Y')}}


def branch_bounds(level):
    """Eight-byte conservative XY bounds for internal nodes.

    Use renderer coordinates, rather than WAD bounds that might not enclose
    the rounded/packed vertices. Four prescaled units cover actor radius;
    runtime screen padding additionally covers fixed-size wireframe icons.
    """
    d = level['data']
    vertices = list(struct.iter_unpack('<hh', d['vertices']))
    segs = list(struct.iter_unpack('<HHbbbbBBBBBB', d['segs']))
    nodes = list(struct.iter_unpack('<hhhhHH', d['nodes']))
    leaves = []
    for word, in struct.iter_unpack('<H', d['ssectors']):
        points = [vertices[v] for s in segs[word & 2047:(word & 2047) + (word >> 11)] for v in s[:2]]
        if not points:
            # Legacy MAP01 has an unused zero-count sentinel. Give any empty
            # leaf the whole map's bounds rather than inventing a small box.
            points = vertices
        leaves.append([min(x for x, y in points) - 4, max(x for x, y in points) + 4,
                       min(y for x, y in points) - 4, max(y for x, y in points) + 4])
    bounds = [None] * len(nodes)
    visiting = set()
    def visit(child):
        if child & 0x8000:
            return leaves[child & 0x7fff]
        if child in visiting:
            raise ValueError('Cyclic BSP')
        if bounds[child] is None:
            visiting.add(child)
            a, b = (visit(n) for n in nodes[child][4:])
            bounds[child] = [min(a[0], b[0]), max(a[1], b[1]),
                             min(a[2], b[2]), max(a[3], b[3])]
            visiting.remove(child)
        return bounds[child]
    for i in range(len(nodes)):
        visit(i)
    # Only farther internal branches are tested; leaf rectangles need not
    # occupy the active SPI slot. Internal-node bounds must fit in 4 KiB.
    raw = b''.join(struct.pack('<hhhh', *b) for b in bounds)
    if len(raw) > 4096:
        raise ValueError('Flash-map bounds exceed reserved SPI slot')
    return raw + bytes(4096 - len(raw))


def generate_assets():
    levels = [level_geometry(code) for code in LEVELS]
    support = [(ROOT / f'data/doom_{code.lower()}_support.bin').read_bytes()
               if code not in DIRECT_MAPS else b'' for code in LEVELS]
    if any(s and (s[:4] != b'DWS1' or gen.align(len(s), 512) > 0x4000) for s in support):
        raise ValueError('Invalid support or overlap with transient effects')
    previews = [gen.make_level_preview(level, frames=PREVIEW_FRAMES) for level in levels]
    if any(len(p) != PREVIEW_FRAMES * 192 or not any(p) for p in previews):
        raise ValueError('Invalid preview')
    if 0x5c00 + sum(map(len, previews)) > 0xb000:
        raise ValueError('Previews overlap active branch bounds')
    data = bytearray()
    sections = []

    def append(name, content):
        start = RECORD * ROM_COUNT + len(data)
        padded = gen.align(len(content), 512)
        data.extend(content)
        data.extend(b'\0' * (padded - len(content)))
        sections.append(dict(name=name, offset=start, bytes=len(content), padded=padded,
                             sha256=hashlib.sha256(content).hexdigest()))
        return start // 512, padded // 512

    supports = [append(code.lower() + '_support', sup) for code, sup in zip(LEVELS, support)]
    preview_sector, preview_sectors = append('previews', b''.join(previews))
    bounds = [append(code.lower() + '_bounds', branch_bounds(level)) for code, level in zip(LEVELS, levels)]
    # Every bundled map keeps nodes and segs in flash; no SPI copies needed.
    nodes = [append(code.lower() + '_nodes', b'') for code in LEVELS]
    segs = [append(code.lower() + '_segs', b'') for code in LEVELS]
    if any(sectors*512 > 0x1400 for sector, sectors in nodes):
        raise ValueError('Decoded BSP overlaps compact seg cache')
    if any(sectors*512 > 0x2c00 for sector, sectors in segs):
        raise ValueError('Compact seg cache exceeds SPI bank zero')
    def array(name, values):
        return f'static const uint16_t {name}[{len(LEVELS)}] PROGMEM={{' + ','.join(f'{v}u' for v in values) + '};\n'
    header = f'''/* Generated by tools/build_flash_bundle.py. Absolute bundle sectors. */
#ifndef DOOM_FLASH_ASSETS_H
#define DOOM_FLASH_ASSETS_H
#include <avr/pgmspace.h>
#include <stdint.h>
#define DOOM_FLASH_PREVIEW_SECTOR {preview_sector}u
#define DOOM_FLASH_PREVIEW_SECTORS {preview_sectors}u
static const char doom_flash_level_names[{len(LEVELS)}][6] PROGMEM={{{','.join('"'+c+'"' for c in LEVELS)}}};
{array('doom_flash_support_sector', [s[0] for s in supports])}
{array('doom_flash_support_sectors', [s[1] for s in supports])}
{array('doom_flash_bounds_sector', [s[0] for s in bounds])}
{array('doom_flash_nodes_sector', [s[0] for s in nodes])}
{array('doom_flash_nodes_sectors', [s[1] for s in nodes])}
{array('doom_flash_segs_sector', [s[0] for s in segs])}
{array('doom_flash_segs_sectors', [s[1] for s in segs])}
#endif
'''
    write_changed(ROOT / 'flash_data/doom_flash_assets.h', header.encode())
    write_changed(ROOT / 'flash_data/assets.bin', bytes(data))
    # Layout constants are shared with DoomChain.h. Reject drift instead of
    # silently packing a bundle with a different number of selectable levels.
    chain = (ROOT / 'DoomChain.h').read_text()
    if gen.macro(chain, 'DOOM_CHAIN_LEVELS') != len(LEVELS):
        raise ValueError('DoomChain level count differs from bundle records')
    return bytes(data), sections


def parse_uze(path):
    b = path.read_bytes()
    if len(b) < HEADER or b[:6] != b'UZEBOX' or b[7] != 0:
        raise ValueError(f'{path}: invalid ATmega644 UZE')
    used = struct.unpack_from('<I', b, 8)[0]
    crc = struct.unpack_from('<I', b, 0x14e)[0]
    dep = struct.unpack_from('<I', b, 0x195)[0]
    if not 0 < used <= LIMIT or len(b) < HEADER + used:
        raise ValueError(f'{path}: invalid program size {used}')
    if zlib.crc32(b[HEADER:HEADER + used]) != crc:
        raise ValueError(f'{path}: program CRC mismatch')
    return b, used, dep


def build(name, flags):
    build_dir = ROOT / name
    build_dir.mkdir(exist_ok=True)
    # Changing flags must invalidate shared objects too, not just the map object.
    config = '\n'.join(flags).encode()
    write_changed(build_dir / 'build.flags', config)
    write_changed(build_dir / 'flash_build.mk', b'include ../default/Makefile\n$(OBJECTS): build.flags\n')
    cmd = ['make', '-f', 'flash_build.mk', f'UZEBOX_ROOT={UZEBOX_ROOT}', *flags, 'all']
    log = build_dir / 'build.log'
    with log.open('w') as output:
        result = subprocess.run(cmd, cwd=build_dir, stdout=output, stderr=subprocess.STDOUT)
    if result.returncode:
        raise RuntimeError(f'{name}: build failed\n' + '\n'.join(log.read_text().splitlines()[-45:]))
    game = next((f.split('=', 1)[1] for f in flags if f.startswith('GAME=')), None)
    if game is None:
        game = 'DoomWireframe_' + next(f.split('=', 1)[1] for f in flags if f.startswith('MAP='))
    b, used, dependency = parse_uze(build_dir / (game + '.uze'))
    if dependency or len(b) > RECORD:
        raise ValueError(f'{name}: child has unexpected dependency')
    sizes = subprocess.check_output(['avr-size', '-A', game + '.elf'], cwd=build_dir, text=True)
    sram = sum(int(n) for _, n in re.findall(r'^(\.(?:data|bss|noinit))\s+(\d+)', sizes, re.M))
    if sram > 3840:
        raise ValueError(f'{name}: {sram} static SRAM bytes leave insufficient stack space')
    print(f'{name}: program {used}/{LIMIT}, static SRAM {sram}/4096', flush=True)
    return b + b'\xff' * (RECORD - len(b)), dict(name=name, program=used, sram=sram)


def verify(bundle_path, records, assets, sections):
    release, used, dependency = parse_uze(bundle_path)
    if dependency != len(release) - RECORD or len(release) != RECORD * len(records) + len(assets):
        raise ValueError('Incorrect composite dependency size')
    if release[HEADER:RECORD] != records[0][HEADER:]:
        raise ValueError('Launcher executable changed during packing')
    for i in range(1, len(records)):
        if release[i * RECORD:(i + 1) * RECORD] != records[i]:
            raise ValueError(f'Child record {i} changed')
    if release[RECORD * len(records):] != assets:
        raise ValueError('Asset region changed')
    for section in sections:
        start, length = section['offset'], section['bytes']
        if hashlib.sha256(release[start:start + length]).hexdigest() != section['sha256']:
            raise ValueError(f"Bad asset offset: {section['name']}")
    print(f'Verified {bundle_path}: {len(records)} ROM records, {len(assets)} asset bytes, {len(release)} total', flush=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--fps', type=int, choices=(0, 1), default=1)
    ap.add_argument('--sfx', type=int, choices=(0, 1), default=1)
    ap.add_argument('--bounds', type=int, choices=(0, 1), default=1)
    args = ap.parse_args()
    assets, sections = generate_assets()
    prefix='adpcm_'
    output_name='MEGADOOM.UZE'
    from build_doom_adpcm import build as build_audio
    audio_offset=RECORD*ROM_COUNT+len(assets)
    audio,audio_metadata=build_audio(audio_offset//512)
    sections.append(dict(name='sampled_audio',offset=audio_offset,bytes=len(audio),padded=len(audio),
                         sha256=hashlib.sha256(audio).hexdigest()))
    assets+=audio
    digest=hashlib.sha256(b'Doom Uzenet lockstep v1\0')
    for path in sorted([*ROOT.glob('*.c'),*ROOT.glob('*.h'),*ROOT.glob('maps/*.h'),
                        *ROOT.glob('audio/*.c'),*ROOT.glob('net/*')]):
        digest.update(path.name.encode()+b'\0'+path.read_bytes())
    digest.update(assets)
    write_changed(ROOT/'flash_data/doom_net_compat.h',
        ('#define DOOM_NET_COMPAT_BYTES '+','.join(map(str,digest.digest()[:4]))+'\n').encode())
    common = ['CHAINLOAD=1', 'EPISODE1=0', 'EXTERNAL_MAP=0', 'EPISODE_LTO=1',
              f'FPS_COUNTER={args.fps}', 'BSP_PVS_PRUNE=0', 'RAM_RENDER_ORDER=0',
              'SPI_PROJECTILES=0', f'BSP_BOUNDS_CULL={args.bounds}',
              'ADPCM_BUNDLE=1']
    configurations = [
        (prefix+'launcher', ['CHAIN_LAUNCHER=1', 'CHAIN_RECORD=0', 'MAP=E1M1',
                            'EXTERNAL_SUPPORT=0', 'GAME=DoomLauncher', 'GAMEOBJ=DoomLauncher.o',
                            'GAME_SOURCE=../DoomLauncher.c', 'SFX=0', 'MUSIC=0',
                            'FAST_HOTPATH=0', 'FAST_SEG_HOTPATH=0', 'SUBSECTOR_ORDER_CACHE=0']),
    ]
    for record, code in enumerate(LEVELS, 1):
        configurations.append((prefix + code.lower(),
            ['CHAIN_LAUNCHER=0', f'CHAIN_RECORD={record}', f'MAP={code}',
             f'EXTERNAL_SUPPORT={int(code not in DIRECT_MAPS)}', f'SFX={args.sfx}', 'MUSIC=1',
             'ADPCM4=1',
             f'ENTITY_INDEX={int(code not in ("E1M1", "MAP01"))}',
             f'FAST_BOUNDS_DEPTH={int(code not in ("E1M1", "MAP01"))}',
             f'HORIZONTAL_CLIP={int(not args.fps or code not in ("E1M1", "MAP01"))}',
             f'DIRECT_SINE256={int(code not in ("E1M1", "MAP01"))}',
             'FAST_HOTPATH=1', f'FAST_SEG_HOTPATH={int(code == "E1M1")}',
             'CHAIN_SPI_NODES=0', 'CHAIN_SPI_SEGS=0',
             'FLASH_SIZE_OPT=0', f'SIZE_EXTRA=-mcall-prologues{" -fno-ipa-sra" if code in ("E1M1", "MAP01") else ""}',
             f'SUBSECTOR_ORDER_CACHE={int(code == "E1M1")}', 'VIEW_CACHE=2',
             'VIEW_CACHE_SIZE=32']))
    for name, flags in list(configurations[1:]):
        netflags=[f for f in flags if not f.startswith('CHAIN_RECORD=')]
        record=1+LEVELS.index(next(f.split('=')[1] for f in flags if f.startswith('MAP=')))+len(LEVELS)
        configurations.append((name+'_net',netflags+['UZENET=1',f'CHAIN_RECORD={record}']))
    records, reports = [], []
    for name, flags in configurations:
        record, report = build(name, common + flags)
        report['map'] = next((f.split('=',1)[1] for f in flags if f.startswith('MAP=')), None)
        report['spi_nodes'] = 'CHAIN_SPI_NODES=1' in flags
        report['spi_segs'] = 'CHAIN_SPI_SEGS=1' in flags
        report['uzenet'] = 'UZENET=1' in flags
        records.append(record); reports.append(report)
    out = ROOT / (prefix+'release')
    out.mkdir(exist_ok=True)
    dep = out / 'dependency.bin'
    dep.write_bytes(b''.join(records[1:]) + assets)
    info = out / 'gameinfo.properties'
    info.write_text((ROOT / 'flash_gameinfo.properties').read_text() +
                    f'\ndependency={dep.as_posix()}\n')
    output = out / output_name
    packlog = out / 'pack.log'
    with packlog.open('w') as log:
        subprocess.run([str(UZEBOX_ROOT / 'bin/packrom'),
                        str(ROOT / (prefix+'launcher') / 'DoomLauncher.hex'), str(output), str(info)],
                       check=True, stdout=log, stderr=subprocess.STDOUT)
    verify(output, records, assets, sections)
    write_changed(ROOT / 'default' / output_name, output.read_bytes())
    print(f'Ready: default/{output_name}. Keep this filename in the SD root; '
          'select MAP with Left/Right, then Start.', flush=True)
    manifest = dict(bundle=output_name, record_bytes=RECORD, records=reports, assets=sections,
                    audio='adpcm',adpcm=audio_metadata,required_spi_banks=2,music_spi_banks=64,
                    fps=args.fps, music=1, sfx=args.sfx, bounds=args.bounds,
                    sha256=hashlib.sha256(output.read_bytes()).hexdigest())
    (out / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    # Native workers need the exact map options and ROM identity, without an
    # AVR toolchain or the local object directories on the deployment host.
    native_sources=sorted({*ROOT.glob('*.c'),*ROOT.glob('*.h'),*ROOT.glob('maps/*.h'),
                           *ROOT.glob('audio/*.c'),*ROOT.glob('audio/*.h'),*ROOT.glob('net/*'),ROOT/'default/Makefile'})
    native=dict(format=1,bundle_sha256=manifest['sha256'],compatibility=list(digest.digest()[:4]),
                sources={p.relative_to(ROOT).as_posix():hashlib.sha256(p.read_bytes()).hexdigest()
                         for p in native_sources if p.is_file()},maps=[])
    for name, flags in configurations:
        if 'UZENET=1' not in flags:continue
        code=next(f.split('=',1)[1] for f in flags if f.startswith('MAP='))
        support=next(s for s in sections if s['name']==code.lower()+'_support')
        native['maps'].append(dict(name=code,flags=common+flags,
                                  support_sector=support['offset']//512,support_sectors=support['padded']//512))
    write_changed(ROOT/'doom_native_build.json',(json.dumps(native,indent=2)+'\n').encode())


if __name__ == '__main__':
    main()
