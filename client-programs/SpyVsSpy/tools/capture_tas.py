#!/usr/bin/env python3
"""Capture original execution under the supplied TAS using FCEUX movie playback.

This records movie frames, lag frames, every frame-end RAM image and source
input-poll results. A checksum mismatch remains explicit. Capture completion
does not prove synchronization with the TAS author's original run or any native
gameplay equivalence. Source work/NMI effects are retained, not filtered out.
"""
import argparse
import csv
from hashlib import sha256
import json
import os
from pathlib import Path
import select
import shutil
import struct
import subprocess
import time
from audit_tas import decode,reverse_byte
from rom import ROOT,source_rom,write_if_changed


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main(args):
    audit_path = ROOT/'data/tas/report.json'
    audit = json.loads(audit_path.read_text())
    source = ROOT/audit['source_movie']
    movie = ROOT/audit['canonical_fm2']
    assert audit['passed'] and h(source)==audit['source_movie_sha256'] and h(movie)==audit['canonical_fm2_sha256']
    _,records = decode(source.read_bytes())
    count = min(args.frames,len(records)) if args.frames else len(records)
    out = ROOT/'data/tas'/('reference-quick' if args.frames else 'reference')
    out.mkdir(parents=True,exist_ok=True)
    shim = out/'realpath.so'
    subprocess.run(['cc','-shared','-fPIC','-Wall','-Wextra','-Werror',str(ROOT/'tools/fceux_realpath.c'),'-o',str(shim)],check=True)
    lua = (ROOT/'tools/reference_tas.lua').read_text().replace('ROOT_LITERAL',json.dumps(str(out))).replace(
        'MOVIE_LITERAL',json.dumps(str(movie))).replace('FRAME_LIMIT_LITERAL',str(count)).replace(
        'INPUT_LITERAL',json.dumps(str(ROOT/audit['inputs'])))
    write_if_changed(out/'capture.lua',lua)
    (out/'done').unlink(missing_ok=True)
    (out/'progress').unlink(missing_ok=True)
    shutil.copyfile(source_rom(),out/'source.nes')
    fceux = Path(args.fceux).resolve()
    xvfb = Path(args.xvfb or shutil.which('Xvfb') or ROOT/'data/reference/host-tools/unpacked/usr/bin/Xvfb').resolve()
    process=display=None
    with (out/'xvfb.log').open('w') as xlog,(out/'fceux.log').open('w') as log:
        try:
            display=subprocess.Popen([str(xvfb),'-displayfd','1','-screen','0','800x600x24','-nolisten','tcp'],stdout=subprocess.PIPE,stderr=xlog)
            if not select.select([display.stdout],[],[],5)[0]:raise TimeoutError('Private Xvfb startup')
            number=display.stdout.readline().decode().strip();assert number.isdecimal()
            env=dict(os.environ,DISPLAY=':'+number,QT_QPA_PLATFORM='xcb',SDL_VIDEODRIVER='x11',LD_PRELOAD=str(shim))
            process=subprocess.Popen([str(fceux),'--no-config','1','--sound','0','--pal','0','--newppu','0',
                '--loadlua',str(out/'capture.lua'),str(out/'source.nes')],cwd=out,env=env,stdout=log,stderr=log)
            # Observe the same live process until terminal capture or an actual
            # child failure. The exec caller may yield without restarting it.
            while not (out/'done').exists():
                if process.poll() is not None:raise RuntimeError('FCEUX exited before capture completion')
                time.sleep(.05)
        finally:
            if process is not None and process.poll() is None:process.terminate();process.wait(timeout=5)
            if display is not None:display.terminate();display.wait(timeout=5);display.stdout.close()
    data=(out/'frame-ram.bin').read_bytes()
    assert data[:8]==b'SPYTAS02' and len(data)==8+count*(28+2048)
    timeline=list(csv.DictReader((out/'frames.csv').open()))
    polls=list(csv.DictReader((out/'polls.csv').open()))
    assert len(timeline)==count
    assert all(int(row['capture_index'])==int(row['movie_frame_before'])==i and int(row['movie_frame_after'])==i+1 for i,row in enumerate(timeline))
    # Determine a single global poll/frame convention from actual input bytes.
    # Do not choose a different offset for each poll or discard mismatches.
    matches={}
    for offset in (-1,0,1):
        bad=0
        for row in polls:
            indexes=[int(row['pad1_latch_frame'])+offset,int(row['pad2_latch_frame'])+offset]
            if not all(0<=index<len(records) for index in indexes):bad+=1;continue
            if [int(row['pad1']),int(row['pad2'])] != [reverse_byte(records[index][pad+1]) for pad,index in enumerate(indexes)]:bad+=1
        matches[str(offset)]=bad
    for i,row in enumerate(timeline):
        values=struct.unpack_from('<7I',data,8+i*(28+2048))
        assert values[:3]==(i,int(row['movie_frame_before']),int(row['movie_frame_after']))
    counts={k:int(v) for line in (out/'counts.txt').read_text().splitlines() for k,v in [line.split()]}
    assert counts['frames']==count and counts['polls']==len(polls)
    predictions=sum([int(row['pad1']),int(row['pad2'])] != [int(row['predicted_pad1']),int(row['predicted_pad2'])] for row in polls)
    assert predictions==counts['prediction_errors']
    assert h(source)==audit['source_movie_sha256'] and h(movie)==audit['canonical_fm2_sha256'] and h(source_rom())==audit['rom_sha256']
    report=dict(passed=True,scope=__doc__,audit_sha256=h(audit_path),sources={str(p):h(p) for p in (
        Path(__file__),ROOT/'tools/reference_tas.lua',ROOT/'tools/audit_tas.py',ROOT/'tools/fceux_realpath.c')},
        emulator=str(fceux),emulator_sha256=h(fceux),region='NTSC',ppu='old',counts=counts,
        movie_frames=count,total_movie_frames=len(records),complete_movie=count==len(records),
        recorded_rom_md5_matches=audit['recorded_rom_md5_matches'],poll_mismatches_by_global_frame_offset=matches,
        source_poll_inputs_verified=bool(polls) and counts['serial_errors']==counts['prediction_errors']==0,
        serial_read_movie_frame_offset=-1,per_serial_read_prediction_errors=counts['prediction_errors'],
        artifacts={p.name:h(p) for p in (out/'frame-ram.bin',out/'frames.csv',out/'polls.csv',out/'bit-mismatches.csv',out/'counts.txt',out/'final.cpu',out/'final.ppu',out/'capture.lua')},
        author_run_synchronization_qualified=False,native_gameplay_verified=False)
    write_if_changed(out/'report.json',json.dumps(report,indent=2)+'\n')
    print(f'PASS: captured {count} original TAS frames, {len(polls)} polls; original author synchronization remains unqualified')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--fceux',default='/usr/games/fceux');p.add_argument('--xvfb');p.add_argument('--frames',type=int)
    main(p.parse_args())
