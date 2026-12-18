#!/usr/bin/env python3
"""Summarize current, hash-bound native-frame evidence without implying TAS parity."""
from hashlib import sha256
import json
import argparse
from pathlib import Path
import struct
import zlib
from rom import ROOT, write_if_changed, source_rom


def h(p):
    return sha256(Path(p).read_bytes()).hexdigest()


def bindings(rows):
    for path,digest in rows.items():
        assert h(ROOT/path)==digest,('Stale evidence',path)


def main(a):
    suffix='' if a.height==224 else str(a.height);target='SpyFrame'+suffix
    build_path=ROOT/('data/native/frame'+suffix+'-build.json')
    build=json.loads(build_path.read_text())
    bindings(build['sources']);bindings(build['toolchain']);bindings(build['linked_objects'])
    for obj in build['objects']:
        bindings(obj['dependencies'])
        if 'source' in obj:
            assert h(ROOT/obj['source'])==obj['source_sha256'],('Changed source',obj['source'])
    assert build['rom_sha256']==h(source_rom())
    elf=ROOT/'default'/(target+'.elf');uze=elf.with_suffix('.uze')
    assert h(elf)==build['elf_sha256'] and h(uze)==build['uze_sha256']
    raw=uze.read_bytes();program=build['program_bytes'];payload=(ROOT/'data/SpyVsSpy.dat').read_bytes()
    assert raw[:6]==b'UZEBOX' and struct.unpack_from('<I',raw,8)[0]==program
    assert raw[0xf200:]==payload and len(raw)==0xf200+len(payload)
    assert set(raw[512+program:0xf200])<={255}
    assert struct.unpack_from('<I',raw,0x14e)[0]==zlib.crc32(raw[512:512+program])
    reports={}
    for name in ('frame-live','frame-work','frame-profile','frame-tiles','graphics-frame-batch'):
        actual_name=name.replace('frame-','frame'+suffix+'-',1) if name in ('frame-live','frame-work','frame-profile') else 'frame-tiles-192' if name=='frame-tiles' and a.height==192 else name
        path=ROOT/'data/tests'/actual_name/'report.json'
        report=json.loads(path.read_text());assert report['passed'],name
        bindings(report['sources'])
        if name.startswith('frame-') and name not in ('frame-tiles',):
            assert any(Path(p).name==target+'.elf' and digest==build['elf_sha256'] for p,digest in report['sources'].items()),name
        reports[name]=dict(report_sha256=h(path),report=report)
    live=reports['frame-live']['report'];work=reports['frame-work']['report'];profile=reports['frame-profile']['report'];tiles=reports['frame-tiles']['report'];gfx=reports['graphics-frame-batch']['report']
    borders=None
    if a.height==192:
        border_path=ROOT/'data/tests/frame192-borders/report.json';borders=json.loads(border_path.read_text())
        assert borders['passed'] and borders['room_views']==394
        bindings(borders['sources'])
        reports['frame-borders']=dict(report_sha256=h(border_path),report=borders)
        admission_path=ROOT/'data/tests/frame-admission/report.json';admission=json.loads(admission_path.read_text())
        assert admission['passed'] and admission['cases']==1024
        bindings(admission['sources'])
        reports['frame-admission']=dict(report_sha256=h(admission_path),report=admission)
        pool_path=ROOT/'data/tests/frame-pool/report.json';pool=json.loads(pool_path.read_text())
        assert pool['passed'] and pool['cases']==65
        bindings(pool['sources'])
        reports['frame-pool']=dict(report_sha256=h(pool_path),report=pool)
    summary=dict(passed=True,scope=__doc__,build_sha256=h(build_path),height=a.height,pixel_scale=[1,1],source_y_bands=build['source_y_bands'],program_bytes=program,
        uze_bytes=len(raw),single_uze=True,rom_sha256=build['rom_sha256'],
        reports={name:row['report_sha256'] for name,row in reports.items()},
        native_work_passes=len(work['passes']),live_publications=len(live['frames']),
        publication_milliseconds=live['publication_milliseconds'],
        native_work_clocks=[r['active_excluding_raster_and_platform'] for r in profile['records']],
        renderer_cases=len(tiles['results']),renderer_pixels=tiles['pixels'],
        sprite_submission_cases=gfx['cases'],admission_cases=1024 if a.height==192 else None,pool_cases=65 if a.height==192 else None,border_room_views=borders['room_views'] if borders else None,stack_guard_bytes=live['stack_guard'],
        instruction_cycle_model=False,tas_qualified=False,frame_alignment_qualified=False,
        full_speed_qualified=live['full_speed_qualified'],audio_waveform_qualified=False,
        rollback_qualified=False,physical_board_qualified=False)
    write_if_changed(ROOT/('data/tests/frame'+suffix+'-summary.json'),json.dumps(summary,indent=2)+'\n')
    print(json.dumps(summary,indent=2))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--height',type=int,choices=(224,192),default=224);main(p.parse_args())
