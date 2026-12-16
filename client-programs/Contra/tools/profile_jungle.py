"""Profile the actual AVR Jungle compositor with CUzeBox's cycle counters."""
import argparse
import bisect
import hashlib
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import time

from emulator_api import Api

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/jungle'


def main():
    ap=argparse.ArgumentParser();ap.add_argument('--streaming',action='store_true');ap.add_argument('--bullets',type=int,default=4);args=ap.parse_args()
    dest=OUT/('streaming-profile' if args.streaming else 'profile');dest.mkdir(exist_ok=True)
    shutil.copy2(ROOT/'default/CONTRA.UZE',dest/'CONTRA.UZE')
    with socket.socket() as sock:
        sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (dest/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=3\n')
    emulator=Path(os.environ.get('CUZEBOX',str(ROOT.parents[1]/'tools/CUzeboxEX/cuzebox')))
    entries=[f for l in (OUT/'CONTRA.sym').read_text().splitlines() if len(f:=l.split())==3]
    symbols={f[-1]:int(f[0],16) for f in entries}
    labels=sorted((int(f[0],16)//2,f[-1]) for f in entries if f[1] in ('T','t'))
    addresses=[a for a,n in labels]
    with (dest/'emulator.log').open('w') as log:
        proc=subprocess.Popen([str(emulator),'--headless','--paused','--unthrottled','--api-port',str(port),
                               '--data-dir',str(dest/'user-data'),str(dest/'CONTRA.UZE')],cwd=dest,
                              env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log)
        try:
            deadline=time.monotonic()+15
            while time.monotonic()<deadline:
                try:api=Api(port);break
                except OSError:
                    if proc.poll() is not None:raise RuntimeError((dest/'emulator.log').read_text())
                    time.sleep(.1)
            else:raise TimeoutError('CUzeBox API')
            def read(name):return int.from_bytes(api.memory('SRAM',symbols[name],2),'little')
            api.command('LOAD_ROM WAIT '+str(dest/'CONTRA.UZE'));api.frames(450)
            if args.streaming:
                api.command(f'WRITE_MEM SRAM {symbols["jungle_benchmark"]&4095} 1')
                api.command(f'WRITE_MEM SRAM {symbols["jungle_actor_count"]&4095} 8')
                api.command(f'WRITE_MEM SRAM {symbols["jungle_bullet_count"]&4095} {args.bullets}')
                api.frames(150)
            cycles=api.command('SD_STATUS')['cpu_cycle'];fields=read('jungle_fields');draws=read('jungle_presented')
            api.command('PROFILE CLEAR');api.command('PROFILE ON');api.frames(240);api.command('PROFILE OFF')
            cycles=api.command('SD_STATUS')['cpu_cycle']-cycles
            fields=(read('jungle_fields')-fields)&65535;draws=(read('jungle_presented')-draws)&65535
            buckets={};instructions=[]
            words=(OUT/'CONTRA.bin').stat().st_size//2
            for start in range(0,words,48):
                for sample in api.command(f'READ_PROFILE {start} {min(48,words-start)}')['samples']:
                    if not sample['cycles']:continue
                    owner=labels[bisect.bisect_right(addresses,sample['pc'])-1][1]
                    buckets[owner]=buckets.get(owner,0)+sample['cycles']
                    instructions.append(sample)
            ranked=sorted(buckets.items(),key=lambda item:-item[1])
            source_lines={}
            c_samples=[sample for sample in instructions if symbols['main']<=sample['pc']*2<symbols['__udivmodsi4']]
            locations=subprocess.check_output(['avr-addr2line','-e',str(OUT/'CONTRA.elf')],
                                              input='\n'.join(hex(s['pc']*2) for s in c_samples)+'\n',text=True).splitlines()
            for sample,location in zip(c_samples,locations):
                source_lines[location]=source_lines.get(location,0)+sample['cycles']
            report=dict(uze_sha256=hashlib.sha256((dest/'CONTRA.UZE').read_bytes()).hexdigest(),
                        cpu_cycles=cycles,fields=fields,draws=draws,
                        logic_hz=fields*28636360/cycles,draw_hz=draws*28636360/cycles,
                        cycles_by_label=ranked,
                        main_cycles_by_source=sorted(source_lines.items(),key=lambda item:-item[1]),
                        hot_instructions=sorted(instructions,key=lambda x:-x['cycles'])[:80])
            (OUT/('streaming-profile.json' if args.streaming else 'profile.json')).write_text(json.dumps(report,indent=2)+'\n')
            print(json.dumps({k:report[k] for k in ('cpu_cycles','fields','draws','logic_hz','draw_hz')},indent=2))
            print('\n'.join(f'{name}: {count:,} cycles' for name,count in ranked[:25]))
            print('Main source hot spots:')
            print('\n'.join(f'{location}: {count:,} cycles' for location,count in report['main_cycles_by_source'][:15]))
        finally:
            if 'api' in locals():api.close()
            proc.terminate();proc.wait(timeout=5)


if __name__=='__main__':main()
