#!/usr/bin/env python3
"""Preserve and decode the supplied FCM without turning movie frames into ticks.

FCM2 decoding follows FCEUX src/oldmovie.cpp convert_fcm/_addjoy and movie.h
at revision 6c3a31a4f2c09be297a32f510e74b383f858773b. Timestamps and reset/power
events are retained. Output pads use the game's $80A6 bit order, not Uzebox
raw pad masks. This is input-format verification, not synchronized gameplay.
"""
import argparse
import base64
from collections import Counter
from hashlib import md5,sha256
import json
from pathlib import Path
import struct
import uuid
from rom import ROOT,Rom,source_rom,write_if_changed

PRIMARY = 'https://github.com/TASEmulators/fceux/blob/6c3a31a4f2c09be297a32f510e74b383f858773b/src/oldmovie.cpp'


def reverse_byte(value):
    return int(f'{value:08b}'[::-1],2)


def decode(raw):
    assert len(raw) >= 54 and raw[:8] == b'FCM\x1a\2\0\0\0'
    flags,frames,rerecords,size,state_at,movie_at = struct.unpack_from('<6I',raw,8)
    assert movie_at+size == len(raw) and 52 <= state_at <= movie_at
    assert flags & 8 or flags & 2, 'Savestate-start conversion requires separate state support'
    name,at = raw.index(0,52),52
    rom_name = raw[at:name].decode('utf-8')
    end = raw.index(0,name+1)
    comment = raw[name+1:end].decode('utf-8')
    assert end < state_at
    events = []
    at = movie_at
    stamp = fixes = 0
    while at < len(raw):
        command = raw[at]
        at += 1
        length = command >> 5 & 3
        assert at+length <= len(raw)
        delta = int.from_bytes(raw[at:at+length],'little')
        at += length
        # Preserve FCEUX's compatibility behavior for pre-0.98.11 timestamps.
        if delta == 0 and length in (1,2):
            assert at < len(raw)
            delta |= raw[at] << (8*length)
            at += 1
            fixes += 1
        stamp += delta
        if command & 128:
            assert command & 31 in (0,1,2), 'Unsupported FCM system command'
        events.append((stamp,command))
    assert at == len(raw)
    pads = [0,0,0,0]
    records = []
    event = 0
    for frame in range(frames):
        system = 1 if frame == 0 and flags & 2 and not flags & 8 else 0
        while event < len(events) and events[event][0] == frame:
            _,command = events[event]
            event += 1
            if command & 128:
                if command & 31 in (1,2):
                    system = command & 31
            else:
                pads[command >> 3 & 3] ^= 1 << (command & 7)
        records.append((system,*pads))
    assert all(frame >= frames for frame,_ in events[event:])
    return dict(flags=flags,frames=frames,rerecord_count=rerecords,event_bytes=size,
        savestate_offset=state_at,movie_offset=movie_at,rom_md5=raw[32:48].hex(),
        emu_version=struct.unpack_from('<I',raw,48)[0],rom_name=rom_name,comment=comment,
        events=len(events),trailing_events=len(events)-event,timestamp_compatibility_fixes=fixes),records


def fm2_records(raw):
    rows = []
    for line in raw.decode('utf-8').splitlines():
        if not line.startswith('|'):
            continue
        parts = line.split('|')
        assert len(parts) == 6 and parts[-2:] == ['','']
        assert len(parts[2]) == len(parts[3]) == 8
        rows.append((int(parts[1]),*(sum(1 << (7-i) for i,c in enumerate(p) if c != '.') for p in parts[2:4]),0,0))
    return rows


def main(args):
    source = Path(args.movie).resolve()
    original = source.read_bytes()
    digest = sha256(original).hexdigest()
    info,records = decode(original)
    assert not any(row[3] or row[4] for row in records), 'Four-score export is not implemented'
    out = ROOT/'data/tas'
    out.mkdir(parents=True,exist_ok=True)
    cross = None
    if args.cross_check_fm2:
        external = Path(args.cross_check_fm2).resolve()
        assert fm2_records(external.read_bytes()) == records, 'Independent FCEUX conversion differs'
        cross = dict(path=str(external),sha256=sha256(external.read_bytes()).hexdigest(),input_records_match=True)
    guid = str(uuid.UUID(bytes=bytes.fromhex(digest[:32]))).upper()
    header = f'''version 3
emuVersion {info['emu_version']}
rerecordCount {info['rerecord_count']}
palFlag {int(bool(info['flags']&4))}
romFilename {info['rom_name']}
romChecksum base64:{base64.b64encode(bytes.fromhex(info['rom_md5'])).decode()}
guid {guid}
fourscore 0
microphone 0
port0 1
port1 1
port2 0
FDS 0
NewPPU 0
RAMInitOption 0
RAMInitSeed 0
comment author {info['comment']}
'''
    def pad_text(value):
        return ''.join(c if value & (1 << (7-i)) else '.' for i,c in enumerate('RLDUTSBA'))
    exported = (header+''.join(f'|{r[0]}|{pad_text(r[1])}|{pad_text(r[2])}||\n' for r in records)).encode()
    assert fm2_records(exported) == records
    write_if_changed(out/'movie.fm2',exported)
    source_pads = [bytes([r[0],*(reverse_byte(v) for v in r[1:])]) for r in records]
    binary = b'SPYTAS01'+struct.pack('<I',len(records))+b''.join(source_pads)
    write_if_changed(out/'inputs.bin',binary)
    runs = []
    for frame,values in enumerate(source_pads):
        if runs and runs[-1]['command_and_source_pads'] == list(values):
            runs[-1]['count'] += 1
        else:
            runs.append(dict(first_movie_frame=frame,count=1,command_and_source_pads=list(values)))
    write_if_changed(out/'input-runs.json',json.dumps(runs,indent=2)+'\n')
    rom = Rom.read(source_rom())
    rom_raw = source_rom().read_bytes()
    loaded_md5 = md5(rom.prg+rom.chr).hexdigest()
    command_counts = Counter(r[0] for r in records)
    report = dict(passed=True,scope=__doc__,tool_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),
        source_movie=str(source.relative_to(ROOT)),source_movie_sha256=digest,source_movie_bytes=len(original),
        format=info,rom_sha256=rom.digest,rom_ines_md5=md5(rom_raw).hexdigest(),
        rom_prg_chr_md5=loaded_md5,recorded_rom_md5_matches=loaded_md5==info['rom_md5'],
        canonical_fm2='data/tas/movie.fm2',canonical_fm2_sha256=sha256(exported).hexdigest(),
        inputs='data/tas/inputs.bin',inputs_sha256=sha256(binary).hexdigest(),
        input_runs='data/tas/input-runs.json',input_runs_sha256=sha256((out/'input-runs.json').read_bytes()).hexdigest(),
        independent_fceux_conversion=cross,command_frame_counts=dict(command_counts),input_runs_count=len(runs),
        primary_converter_source=PRIMARY,format_documentation='https://fceux.com/web/help/fcm.html',
        frame_convention='Zero-based original movie frames, including lag frames; not source simulation ticks.',
        pad_convention='Per-pad source $80A6 order: A80 B40 Select20 Start10 Up08 Down04 Left02 Right01.',
        initial_commands=[list(r) for r in records[:4]],
        original_movie_unchanged=sha256(source.read_bytes()).hexdigest()==digest,
        input_format_qualified=True,rom_identity_qualified=loaded_md5==info['rom_md5'],
        original_replay_synchronized=False,native_gameplay_verified=False)
    assert report['original_movie_unchanged']
    write_if_changed(out/'report.json',json.dumps(report,indent=2)+'\n')
    print(f"PASS: decoded {len(records)} TAS movie frames and {info['events']} events; recorded ROM checksum match={report['recorded_rom_md5_matches']}")


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--movie',default=str(ROOT/'resources/sirvg-spyvsspy.fcm'))
    p.add_argument('--cross-check-fm2')
    main(p.parse_args())
