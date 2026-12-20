#!/usr/bin/env python3
"""Measure exclusive native game work separately from raster and frame waits."""
import argparse
from collections import Counter
from hashlib import sha256
import json
from pathlib import Path
import re
import subprocess
import sys
from mainloop_oracle import WorkEmulator
from rom import ROOT,write_if_changed


def main(a):
    a.emulator=str(Path(a.emulator).resolve())
    ram13=getattr(a,'ram13',False);suffix='-ram13' if ram13 else ('' if a.height==224 else str(a.height));target='SpyRam13' if ram13 else 'SpyFrame'+suffix;build='data/native/frame'+suffix+'-build.json'
    elf=ROOT/'default'/(target+'.elf');meta=json.loads((ROOT/build).read_text());assert meta['elf_sha256']==sha256(elf.read_bytes()).hexdigest()
    d=ROOT/('data/tests/frame'+suffix+'-profile');sy={p[2]:int(p[0],16) for line in subprocess.check_output([a.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    inputs={str(p):sha256((ROOT/p).read_bytes()).hexdigest() for p in ('tools/profile_frame_native.py','default/'+target+'.elf','default/'+target+'.uze','default/'+target+'.map',build)}
    if ram13:inputs['tools/profile_frame_spi.py']=sha256((ROOT/'tools/profile_frame_spi.py').read_bytes()).hexdigest()
    roles={r['command'][-1]:r.get('source',Path(r['command'][-1]).stem) for r in meta['objects']}
    def role(obj):
        if obj in roles:return roles[obj]
        m=re.search(r'game-(\d+)\.o$',obj)
        if m:return meta['objects'][int(m[1])]['source']
        return Path(obj).stem
    mapping=elf.with_suffix('.map').read_text().split('Linker script and memory map',1)[1]
    ranges=[(int(start,16)//2,(int(start,16)+int(size,16))//2,('<raster helpers>' if section in ('.text.spy_r13_install','.text.spy_r13_restore_background','.text.spy_r13_band_palette') else role(obj))) for section,start,size,obj in re.findall(r'^\s+(\.text[\w.$]*|\.spy_m13_low)\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S+\.o)',mapping,re.M) if int(size,16)]
    assert len(ranges)>50
    records=[]
    with WorkEmulator(a.emulator,elf.with_suffix('.uze'),d/'emulator',filename='SpyVsSpy.uze') as emu:
        def stop(n):
            emu.command(f'RUN_TO {sy[n]//2}');emu.wait();r=emu.command('READ_REGS');assert r['pc']&32767==sy[n]//2,(n,r);return r
        stop('main');emu.command('SD_RESET');emu.command(f"BREAK SET {sy['spy_frame_failed']//2}");stop('spy_frame_initialized');stop('spy_frame_published')
        for i in range(3):
            before=stop('spy_frame_game_begin');emu.command('PROFILE CLEAR');emu.command('PROFILE ON');after=stop('spy_frame_game_done');emu.command('PROFILE OFF');counts=Counter()
            for lo in range(0,32768,64):
                for sample in emu.command(f'READ_PROFILE {lo} 64')['samples']:
                    if sample['hits']:counts[next((name for l,h,name in ranges if l<=sample['pc']<h),'<other>')]+=sample['cycles']
            row=dict(index=i,wall_cycles=after['cycle']-before['cycle'],objects=counts,active_excluding_raster_and_platform=sum(c for n,c in counts.items() if n not in ('src/mode13_video.S','src/live_fast_platform.S','<raster helpers>') and not n.endswith('soundMixerNull.s')))
            records.append(row);print('Native game work',i,row,flush=True);stop('spy_frame_published')
    if ram13:
        subprocess.run([sys.executable,'-B',str(ROOT/'tools/profile_frame_spi.py'),'--ram13','--phase','tick','--tag','optimized','--emulator',a.emulator,'--avr-prefix',a.avr_prefix],check=True,cwd=ROOT)
    for p,h in inputs.items():assert sha256((ROOT/p).read_bytes()).hexdigest()==h,p
    write_if_changed(d/'report.json',json.dumps(dict(passed=True,scope=__doc__,sources=inputs,emulator_sha256=sha256(Path(a.emulator).read_bytes()).hexdigest(),records=records),indent=2)+'\n')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--ram13',action='store_true');p.add_argument('--height',type=int,choices=(224,192),default=224);main(p.parse_args())
