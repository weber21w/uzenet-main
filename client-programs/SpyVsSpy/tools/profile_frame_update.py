#!/usr/bin/env python3
"""Identify renderer paths and exclusive costs in a captured native update.

Use the same input schedule as check_frame_live, without changing the runtime.
The update index is zero-based; index4 reproduces its first large image change.
"""
import argparse
from bisect import bisect_right
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import re
import subprocess
from mainloop_oracle import WorkEmulator
from frame_state_view import logical_state
from rom import ROOT, write_if_changed


def h(p):
    return sha256(Path(p).read_bytes()).hexdigest()


def main(a):
    suffix='-ram13' if a.ram13 else ('' if a.height==224 else str(a.height));target='SpyRam13' if a.ram13 else 'SpyFrame'+suffix;build='data/native/frame'+suffix+'-build.json'
    elf=ROOT/'default'/(target+'.elf')
    meta=json.loads((ROOT/build).read_text())
    assert h(elf)==meta['elf_sha256']
    sources={p:h(ROOT/p) for p in ('tools/profile_frame_update.py','tools/frame_state_view.py','tools/mainloop_oracle.py',
        'tools/emulator.py','default/'+target+'.elf','default/'+target+'.uze',
        'default/'+target+'.map',build)}
    sy={p[2]:int(p[0],16) for line in subprocess.check_output([a.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    roles={r['command'][-1]:r.get('source',Path(r['command'][-1]).stem) for r in meta['objects']}
    mapping=elf.with_suffix('.map').read_text().split('Linker script and memory map',1)[1]
    ranges=[(int(start,16)//2,(int(start,16)+int(size,16))//2,
        '<raster helpers>' if section in ('.text.spy_r13_install','.text.spy_r13_restore_background','.text.spy_r13_band_palette') else roles.get(obj,Path(obj).stem),section)
        for section,start,size,obj in re.findall(r'^\s+(\.text[\w.$]*|\.spy_m13_low)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+\.o)',mapping,re.M) if int(size,16)]
    # Attribute helper costs inside the large renderer section to labels in
    # its debug source. SPI primitive costs remain their own exclusive bucket.
    paths={};active=None
    for line in subprocess.check_output([a.avr_prefix+'objdump','-G',str(elf)],text=True).splitlines():
        if m:=re.match(r'\s*\d+\s+SOL\s+\d+\s+\d+\s+[0-9a-f]+\s+\d+\s+(.*)',line):
            active=m[1].strip()
        elif active and (m:=re.match(r'\s*\d+\s+SLINE\s+\d+\s+(\d+)\s+([0-9a-f]+)',line)):
            if int(m[2],16):paths[int(m[2],16)//2]=(active,int(m[1]))
    starts=sorted(paths);labels={}
    for path,line in paths.values():
        p=Path(path)
        if p.is_file() and p not in labels:
            source=p.read_text().splitlines();marks=[(i+1,s[:-1]) for i,s in enumerate(source) if re.match(r'^\.?[\w.]+:$',s)]
            labels[p]=marks
    def location(pc):
        i=bisect_right(starts,pc)-1
        if i<0:return '<unknown>'
        path,line=paths[starts[i]];p=Path(path);marks=labels.get(p,[])
        label=next((s for n,s in reversed(marks) if n<=line),'<header>')
        return str(p.name)+':'+label
    directory=ROOT/'data/tests'/f'frame{suffix}-update-{a.index}'
    entries=[];objects=Counter();sections=Counter();helpers=Counter();hits=Counter()
    with WorkEmulator(a.emulator,elf.with_suffix('.uze'),directory/'emulator',filename='SpyVsSpy.uze') as emu:
        def stop(name):
            emu.command(f'RUN_TO {sy[name]//2}');emu.wait();r=emu.command('READ_REGS')
            assert r['pc']&32767==sy[name]//2,(name,r)
            return r
        def byte(name):return emu.memory('SRAM',sy[name]&4095,1)[0]
        stop('main');emu.command('SD_RESET');emu.command(f"BREAK SET {sy['spy_frame_failed']//2}");stop('spy_frame_initialized')
        for i in range(a.index):
            stop('spy_frame_published')
            moving=2<=i+1<6
            pad0,pad1=(128,64) if moving else (0,0)
            if getattr(a,'session',False):
                phase=i+1
                if 2<=phase<36:pad0,pad1=128,64
                elif 36<=phase<65:pad0,pad1=16,32
                elif 65<=phase<80:pad0,pad1=256,256
                elif 84<=phase<95:pad0,pad1=1,1
                elif phase in (100,110):pad0,pad1=8,8
            emu.command(f'SET_INPUT 0 {pad0} 1000000')
            emu.command(f'SET_INPUT 1 {pad1} 1000000')
            emu.command('STEP_INTO');emu.wait()
        begin=stop('spy_frame_present');stop('spy_r13_render_preflight' if a.ram13 else 'spy_m13_render')
        before=dict(valid=byte('spy_m13_valid'),background_dirty=byte('spy_m13_bg_dirty'),
            bg_tiles=byte('spy_m13_bg_count'),total_tiles=byte('spy_m13_count'),
            frame_counter=int.from_bytes(emu.memory('SRAM',sy['spy_frame_number']&4095,4),'little'))
        state=emu.memory('SPIRAM',0x10000,256)
        before['rooms']=[list(state[0x22:0x25]),list(state[0x42:0x45])]
        before['shared_view']=state[0x8b]
        raw=bytearray(emu.memory('SPIRAM',0x10000,2048))
        # Renderer entry has already saved its borrowed game cache to SPI.
        raw[0x7a0:0x7c0]=emu.memory('SRAM',0xf1c,32)
        raw=logical_state(raw,sy,lambda p,n:emu.memory('SRAM',p,n))
        write_if_changed(directory/'source-ram.bin',bytes(raw))
        write_if_changed(directory/'video.bin',emu.memory('SPIRAM',0x15000,2340))
        emu.command('PROFILE CLEAR');emu.command('PROFILE ON')
        pc=sy['spy_r13_sprites' if a.ram13 else 'spy_m13_sprites']//2;emu.command(f'BREAK SET {pc}')
        while True:
            emu.command(f"RUN_TO {sy['spy_frame_published']//2}");emu.wait();r=emu.command('READ_REGS')
            if r['pc']&32767==sy['spy_frame_published']//2:break
            assert r['pc']&32767==pc,r
            entries.append(dict(cycle=r['cycle'],bg_tiles=byte('spy_m13_bg_count'),
                total_tiles=byte('spy_m13_count'),**({} if a.ram13 else dict(
                    direct=byte('spy_frame_direct'),damage_all=byte('spy_frame_damage_all')))))
            if a.ram13:entries[-1]['rom_hud_candidate_cells']=byte('spy_r13_keep_hud')
            emu.command(f'BREAK CLEAR {pc}');emu.command('STEP_INTO');emu.wait();emu.command(f'BREAK SET {pc}')
        finish=r;emu.command('PROFILE OFF')
        for lo in range(0,32768,64):
            for sample in emu.command(f'READ_PROFILE {lo} 64')['samples']:
                if not sample['hits']:continue
                hits[sample['pc']]=sample['hits']
                obj,section=next(((n,s) for l,u,n,s in ranges if l<=sample['pc']<u),('<other>','<other>'))
                objects[obj]+=sample['cycles'];sections[section]+=sample['cycles'];helpers[location(sample['pc'])]+=sample['cycles']
    for p,digest in sources.items():assert h(ROOT/p)==digest,p
    report=dict(passed=True,scope=__doc__,sources=sources,index=a.index,renderer_entry=before,
        sprite_passes=entries,render_wall_cycles=finish['cycle']-begin['cycle'],objects=objects,
        sections=sections.most_common(30),helpers=helpers.most_common(50),
        important_hits={n:hits[sy[n]//2] for n in ('spy_frame_stage_fallback','spy_frame_direct_pixel','spy_frame_direct_tile_ready','spy_frame_deferred_tile',
            'spy_frame_spi_tile','spy_frame_pool_allocate','spy_frame_retired_allocate','spy_frame_damage_box','spy_frame_sprite_damage_once','SpiRamReadU8','SpiRamWriteU8','SpiRamReadInto','SpiRamWriteFrom') if n in sy},
        emulator_sha256=h(a.emulator))
    write_if_changed(directory/'report.json',json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2),flush=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True)
    p.add_argument('--height',type=int,choices=(224,192),default=224);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--index',type=int,default=4);p.add_argument('--ram13',action='store_true');p.add_argument('--session',action='store_true')
    main(p.parse_args())
