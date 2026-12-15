#!/usr/bin/env python3
"""Measure foreground drawing work and redraw rate in deterministic AVR scenes."""
import argparse,bisect,json,os,subprocess,sys,tempfile,time
from pathlib import Path
from test_pair_rom import ROOT,layout
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--emulator-root',required=True,type=Path)
p.add_argument('--rom',type=Path,default=ROOT/'build/MINIGOLF.UZE')
p.add_argument('--elf',type=Path,default=ROOT/'build/MiniGolf.elf')
p.add_argument('--output',required=True,type=Path)
a=p.parse_args();sys.path.insert(0,str(a.emulator_root/'tools'))
from cuzebox_api import CUzeBoxApi
from test_uzenet_room import port
offsets=layout();symbols={}
for line in subprocess.check_output(['avr-nm','-S','-n',str(a.elf)],text=True).splitlines():
    parts=line.split()
    if len(parts)==4:addr,size,kind,name=parts;has_size=int(size,16)>0
    elif len(parts)==3:addr,kind,name=parts;has_size=False
    else:continue
    if kind=='T' or (kind=='t' and has_size):symbols[int(addr,16)//2]=name
starts=sorted(symbols)
with tempfile.TemporaryDirectory(prefix='mg-benchmark-') as tmp:
    work=Path(tmp);(work/'config.cfg').write_text('ResidentBootloader=0\n');apiport=port();log=(work/'emulator.log').open('w')
    process=subprocess.Popen([str(a.emulator_root/'cuzebox'),'--headless','--api-port',str(apiport),str(a.rom.resolve())],cwd=work,stdout=log,stderr=log,env={**os.environ,'SDL_AUDIODRIVER':'dummy','SDL_VIDEODRIVER':'dummy'})
    api=CUzeBoxApi(port=apiport)
    try:
        api.wait_ready(15)
        def cmd(text):
            r=api.command(text);assert r.get('ok'),(text,r);return r
        cmd('LOAD_SYMBOLS '+str(a.elf.resolve()));time.sleep(.4)
        base=cmd('READ_SYMBOL mg_game')['addr'];draw=cmd('READ_SYMBOL MgDisplay')['addr'];tick=cmd('READ_SYMBOL MgTick')['addr']
        def write(field,data):cmd('WRITE_MEM SRAM '+str(base+offsets[field])+' '+' '.join(str(n) for n in data))
        def run(n):cmd('RUN_FRAMES '+str(n));api.wait_run_complete(15)
        def hits(addr):return cmd(f'READ_PROFILE {addr} 1')['samples'][0]['hits']
        def measure():
            run(8);cmd('PROFILE CLEAR');cmd('PROFILE ON');run(120);cmd('PROFILE OFF')
            draws=hits(draw);ticks=hits(tick);totals={};address=0
            while address<32768:
                samples=cmd(f'READ_PROFILE {address} 128')['samples'];assert samples
                for sample in samples:
                    if sample['cycles']:
                        i=bisect.bisect_right(starts,sample['pc'])-1
                        if i>=0:
                            name=symbols[starts[i]];totals[name]=totals.get(name,0)+sample['cycles']
                address+=len(samples)
            graphics=sum(v for k,v in totals.items() if k in ('MgDisplay','memcpy_P','apply') or k.startswith(('MgDraw','MgRaster','Arduboy','Draw','Sprites')))
            return {'frames':120,'redraws':draws,'redraws_per_second':draws/2,'game_ticks':ticks,'graphics_cycles_per_redraw':round(graphics/draws),'top_cycles':sorted(totals.items(),key=lambda kv:-kv[1])[:20]}
        results={'title':measure()};print('title',results['title'],flush=True)
        def button(mask):cmd(f'SET_INPUT 0 {mask} 6');run(10);cmd('CLEAR_INPUT 0');run(10)
        button(256);button(256);run(100)
        results['hud']=measure();print('hud',results['hud'],flush=True)
        write('online',[1]);write('chatEditing',[1]);write('chatLength',[3]);write('chatDraft',list(b'www\0'))
        results['chat']=measure();print('chat',results['chat'],flush=True)
        a.output.write_text(json.dumps(results,indent=2)+'\n')
    finally:
        api.close();process.terminate();process.wait(5);log.close()
