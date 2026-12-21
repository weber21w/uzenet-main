"""Add the captured Bison warps to a normalized 98-profile sequence bank."""
import json
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def add_warps(bank, combat, attributes):
    capture = json.loads((ROOT/'assets/bison-warps.json').read_text())
    profiles = list(struct.iter_unpack('<HH', bank[:392]))
    frames = bytes(bank[392:combat])
    compact = bytearray()
    offsets = {}
    for move, (first, count) in enumerate(profiles):
        sequence = frames[first*5:(first+count)*5]
        if sequence not in offsets:
            offsets[sequence] = len(compact)//5
            compact.extend(sequence)
        profiles[move] = offsets[sequence], count
    for variant in capture['variants']:
        move, offset = variant['move'], variant['offset']
        timeline = capture['backward' if move & 1 else 'forward']
        first = len(compact)//5
        for phase, (pose, duration) in enumerate(timeline):
            for tick in range(duration):
                arrival = phase == 6 and tick == 0
                flags = 128 if arrival else 64 if phase == 5 else 0
                compact.extend(struct.pack('<BBbBB', pose, 0, offset if arrival else 0, flags, 49))
        profiles[move] = first, len(compact)//5-first
    assert len(compact) <= len(frames)
    result = bytearray(bank)
    result[:392] = b''.join(struct.pack('<HH', *p) for p in profiles)
    result[392:combat] = compact.ljust(len(frames), b'\0')
    for variant in capture['variants']:
        offset = attributes+variant['move']*6
        result[offset:offset+6] = bytes([0, 0, 17, 0, 255, 1])
    return bytes(result)


def archive_bank(archive, meta):
    _, bank, _, combat, _, attributes, *_ = meta['fighter_registry'][8]
    end = meta['fighter_registry'][9][1]
    for source, target, length in meta['boot_plan']:
        if target <= bank < end <= target+length:
            start = source+bank-target
            return start, start+end-bank, combat, attributes
    raise ValueError('Bison sequence bank is outside the boot plan')


def verify_archive(archive, meta):
    start, end, combat, attributes = archive_bank(archive, meta)
    bank = archive[start:end]
    for move in range(78, 82):
        first, count = struct.unpack_from('<HH', bank, move*4)
        if count not in (57, 58) or bank[attributes+move*6+1] != 0:
            raise SystemExit('Rebuild assets with tools/build_assets.py to include Bison’s teleport profiles.')
        assert 392+(first+count)*5 <= combat
