#!/usr/bin/env python3
"""Source-pose capacity audit, not a complete-game reachability bound.

Count original opaque pixels with NES admission, all 64 tile phases, and
optionally replay stress pictures through the existing native RAM13 fixture.
Native costs exclude active raster/interrupt overhead and do not qualify FPS.
No production runtime, original ROM or deployment artifact is modified.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys

from rom import ROOT, Rom, source_rom, write_if_changed
from metasprites import extract_metasprites
from action_assets import extract_action_data
from audit_rgb_tile_demand import touched_cells


def digest(p):return sha256(Path(p).read_bytes()).hexdigest()


def main(a):
    rom=Rom.read(source_rom());out=ROOT/'data/analysis/attack-tile-demand'
    m=json.loads(extract_metasprites(rom)[0]['metasprites/catalog.json'])
    actions=json.loads(extract_action_data(rom)[0]['actions/metadata.json'])
    def emit(command,x,y):
        return [bytes(((y+dy-1)&255,tile,attr,(x+dx)&255))
            for rec in m['commands'][command] for dx,dy,attr,tile in m['records'][rec]['quads']]
    def oam(records):
        assert len(records)<=64
        return b''.join(records)+bytes((240,0,0,0))*(64-len(records))
    def cells(records):return touched_cells(rom.chr,0x90,0x1e,oam(records))
    def sweep(commands):
        rows=[]
        for command in sorted(commands):
            for x in range(8):
                for y in range(8):
                    records=emit(command,88+x,64+y)
                    rows.append(dict(command=command,x_phase=x,y_phase=y,
                        records=len(records),tiles=len(cells(records))))
        return dict(cases=len(rows),maximum=max(rows,key=lambda r:r['tiles']),
            both_anchor_coordinates_unaligned=max((r for r in rows if r['x_phase'] and r['y_phase']),key=lambda r:r['tiles']))
    groups={}
    for actor in (0,32):
        for weapon,pair in ((14,(7,8)),(15,(9,10))):
            tokens={t//2 for s in actions['scripts'] if s['actor']==actor and s['action'] in pair for t in s['tokens']}
            commands={r['bytes'][0] for r in actions['records'] if r['actor']==actor and r['index'] in tokens}
            groups[f'actor{actor}-weapon{weapon}']=sweep(commands)
        groups[f'actor{actor}-all-action-records']=sweep({r['bytes'][0] for r in actions['records'] if r['actor']==actor})
    hud=[]
    for ptr,y in ((0xef01,16),(0xef12,120)):
        data=rom.prg[ptr-0x8000:ptr-0x8000+17];assert data[-1]==128
        hud.extend(bytes(((y+data[i+1]-1)&255,data[i+3],data[i+2],24+data[i])) for i in range(0,16,4))
    base=bytearray((ROOT/'data/rgb/peak/peak.cpu').read_bytes())
    ppu=(ROOT/'data/rgb/peak/peak.ppu').read_bytes()
    cases=[]
    for name,actors,full_background in (
        ('separated-knife-attacks',((0x16,93,56),(0x32,189,96)),True),
        ('separated-knife-attacks-warm',((0x16,101,56),(0x32,189,96)),False),
        ('separated-action24-effects',((0x3d,91,64),(0x3d,187,168)),True),
        ('separated-action24-effects-warm',((0x3d,99,64),(0x3d,187,168)),False),
    ):
        players=[q for command,x,y in actors for q in emit(command,x,y)]
        records=players+hud;raw=oam(records);cpu=bytearray(base)
        cpu[0:2]=bytes((0x90,0x1e));cpu[0x200:0x300]=raw
        cpu[0x300:0x400]=raw
        write_if_changed(out/(name+'.cpu'),cpu);write_if_changed(out/(name+'.ppu'),ppu)
        cases.append(dict(name=name,actors=[dict(command=c,x=x,y=y) for c,x,y in actors],
            full_background=full_background,
            oam_records=len(records),player_touched_tiles=len(cells(players)),
            all_sprite_touched_tiles=len(cells(records)),cpu=bytes(cpu)))
    # Check the host expansion against execution of the source draw routine.
    if a.py65_path:sys.path.insert(0,str(Path(a.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    from check_graphics import reference
    verified=0
    for case in cases:
        for actor in case['actors']:
            before=bytearray(2048);before[0:2]=bytes((0x90,0x1e))
            before[0x69]=actor['command'];before[0x67]=actor['x'];before[0x68]=actor['y']
            before[0x300:0x400]=bytes((240,0,0,0))*64
            video=ppu[0x2000:0x2800]+ppu[0x3f00:0x3f20]+bytes((0x1e,0,0,0))
            after,*_=reference(MPU,rom,12,0,bytes(before),video,bytes(3))
            expected=oam(emit(actor['command'],actor['x'],actor['y']))
            assert after[0x300:0x400]==expected,(case['name'],'original sprite producer')
            verified+=1
    if a.emulator:
        from mainloop_oracle import WorkEmulator
        from check_fat import write_memory
        from ram13_pixels import decode
        from check_sparse import reference_line
        from title_assets import dac
        from nes_colors import NES_REFERENCE_RGB
        from rom import chr_pixels
        elf=ROOT/'data/tests/ram13-jobs/ram13.elf'
        fixture=json.loads((elf.parent/'report.json').read_text());assert fixture['passed']
        for path,h in fixture['sources'].items():assert digest(ROOT/path)==h,('stale fixture',path)
        assert digest(elf)==fixture['elf_sha256'] and digest(elf.with_suffix('.uze'))==fixture['uze_sha256']
        sy={p[2]:int(p[0],16) for s in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(p:=s.split())==3}
        adr=lambda n:sy[n]&65535
        with WorkEmulator(a.emulator,elf.with_suffix('.uze'),out/'native') as e:
            def stop(n):
                e.command(f'RUN_TO {sy[n]//2}');e.wait();r=e.command('READ_REGS')
                assert r['pc']&32767==sy[n]//2,(n,r)
                return r
            stop('m13_test_ready');write_memory(e,'SPIRAM',0,(ROOT/'data/SpyVsSpy.dat').read_bytes())
            for case in cases:
                stop('m13_test_ready')
                video=ppu[0x2000:0x2800]+ppu[0x3f00:0x3f20]+bytes((0x1e,0,0,0))
                write_memory(e,'SPIRAM',0x15000,video);write_memory(e,'SPIRAM',0x10200,case['cpu'][0x200:0x300])
                write_memory(e,'SRAM',adr('m13_test_control'),case['cpu'][:2])
                write_memory(e,'SRAM',adr('m13_test_operation'),b'\0')
                write_memory(e,'SRAM',adr('spy_m13_bg_dirty'),bytes([case['full_background']]))
                begin=stop('spy_m13_render');publication=stop('spy_r13_publish_begin');end=stop('m13_test_built')
                byte=lambda n:e.memory('SRAM',adr(n),1)[0]
                case['native']=dict(status=byte('m13_test_status'),background_tiles=byte('spy_m13_bg_count'),
                    rom_hud_tiles=byte('spy_r13_keep_hud'),allocated_ram_tiles=byte('spy_r13_free'),restore_records=byte('spy_r13_restore_count'))
                n=case['native'];n['required_ram_tiles']=n['background_tiles']+case['all_sprite_touched_tiles']-n['rom_hud_tiles']
                n['component_clocks']=end['cycle']-begin['cycle']
                n['publication_clocks']=end['cycle']-publication['cycle']
                if a.require_fit:assert n['status']==0 and n['required_ram_tiles']<=64,(case['name'],n)
                if n['status']==0:
                    assert n['allocated_ram_tiles']==n['required_ram_tiles'],(case['name'],'footprint/allocation disagreement')
                    native=e.memory('SRAM',0x100,3228);restore=e.memory('SRAM',adr('spy_r13_restore'),3*n['restore_records'])
                    n['copied_background_tile_ids']={str(k):sum(restore[i+2]==k for i in range(0,len(restore),3) if not restore[i+1]&128)
                        for k in sorted({restore[i+2] for i in range(0,len(restore),3) if not restore[i+1]&128})}
                    actual=decode(native,restore,n['background_tiles'],adr('vram'),e.memory('SRAM',adr('spy_r13_band_live'),2))
                    expected=b''.join(bytes(dac(NES_REFERENCE_RGB[c&63]) for c in reference_line(chr_pixels(rom.chr),case['cpu'],ppu,y)[3][16:240]) for y in (*range(16,112),*range(120,216)))+bytes(224*4)
                    assert actual==expected,(case['name'],'native pixels')
                    n['original_pixels_verified']=True
                else:assert n['status']==2 and n['required_ram_tiles']>64,n
    for case in cases:case.pop('cpu')
    sources={p:digest(ROOT/p) for p in ('tools/audit_attack_tiles.py','tools/metasprites.py','tools/action_assets.py',
        'tools/audit_rgb_tile_demand.py','data/rgb/peak/peak.cpu','data/rgb/peak/peak.ppu')}
    if a.emulator:
        sources.update({str(p.relative_to(ROOT)):digest(p) for p in (elf,elf.with_suffix('.uze'),elf.parent/'report.json')})
        sources.update(fixture['sources'])
    result=dict(passed=True,scope=__doc__,rom_sha256=rom.digest,sources=sources,pose_sweeps=groups,
        native_replay=bool(a.emulator),fit_required=bool(a.require_fit),
        source_draw_calls_verified=verified,stress_cases=cases,complete_game_bound=False,
        stress_arrangement_naturally_reachable_qualified=False)
    write_if_changed(out/'report.json',json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator');p.add_argument('--py65-path');p.add_argument('--require-fit',action='store_true')
    a=p.parse_args()
    if a.require_fit and not a.emulator:p.error('--require-fit needs --emulator')
    main(a)
