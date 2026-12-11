#!/usr/bin/env python3
"""Exercise prepared offline bench ROMs using an emulator, never instruments."""
import argparse
import hashlib
import json
import socket
import subprocess
import sys
import tempfile
from collections import Counter
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('emulator',type=Path);p.add_argument('emulator_source',type=Path)
a=p.parse_args()
sys.path.insert(0,str(a.emulator_source.resolve()/'tools'))
from cuzebox_api import CUzeBoxApi
out=ROOT/'build/hardware-test'
manifest=json.loads((out/'manifest.json').read_text())
for name,profile in manifest['profiles'].items():
    rom=out/profile['uze'];assert hashlib.sha256(rom.read_bytes()).hexdigest()==profile['sha256']
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    with tempfile.TemporaryDirectory() as temp:
        cfg=Path(temp)/'cfg';cfg.write_text('ResidentBootloader=0\nRenderPath=3\nSerialRoute="0"\nEspEmulationModel="0"\n')
        with (out/name/'emulator.log').open('w') as log:
            proc=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--config',str(cfg),'--api-port',str(port),str(rom)],cwd=temp,stdout=log,stderr=log)
            api=CUzeBoxApi(port=port)
            try:
                api.wait_ready(20);api.command('RUN_FRAMES 60');api.wait_run_complete(20)
                api.command('AUDIO_DEBUG ENABLE');api.command('AUDIO_DEBUG CLEAR')
                api.command('LOGIC_TRACE MASK 4');api.command('LOGIC_TRACE CLEAR');api.command('LOGIC_TRACE ENABLE')
                api.command('RUN_FRAMES 4');api.wait_run_complete(15)
                api.command('LOGIC_TRACE DISABLE');info=api.command('AUDIO_DEBUG STATUS');events=[]
                for seq in range(info['first_seq'],info['first_seq']+info['count'],128):events+=api.command(f'AUDIO_DEBUG READ {seq} 128')['events']
                assert all(z['seq']==x['seq']+1 for x,z in zip(events,events[1:])), 'Incomplete API trace'
                values=[e['value'] for e in events]
                assert info['event_total']==2096,info
                assert set(values)==set(profile['pcm_pattern']),(name,set(values))
                if name=='high':assert all(x!=y for x,y in zip(values,values[1:]))
                if name=='low':
                    transitions=[i for i in range(1,len(values)) if values[i]!=values[i-1]]
                    assert all(b-a==2 for a,b in zip(transitions,transitions[1:]))
                gaps=Counter((b['cycle']-x['cycle'])&0xffffffff for x,b in zip(events,events[1:]))
                assert set(gaps)<=set(range(908,913)),gaps
                trace=api.command('LOGIC_TRACE STATUS');edges=[]
                for seq in range(trace['first_seq'],trace['first_seq']+trace['count'],256):edges+=api.command(f'LOGIC_TRACE READ {seq} 256')['events']
                falls=[];widths=[];last=None
                for e in edges:
                    if e['type']!='SYNC':continue
                    if not e['value']:last=e['abs_cycle'];falls.append(last)
                    elif last is not None:widths.append(e['abs_cycle']-last);last=None
                assert set(widths)=={68,136,774},set(widths)
                assert set(b-x for x,b in zip(falls,falls[1:]))=={910,1820}
                symbols={}
                for line in (out/name/'symbols.txt').read_text().splitlines():
                    f=line.split()
                    if len(f)==3:symbols[f[2]]=int(f[0],16)&4095
                assert api.command(f'READ_MEM SRAM {symbols["free_tile_index"]} 1')['values']==[4]
                before=api.command(f'READ_MEM SRAM {symbols["sprites"]} 1')['values'][0]
                api.command('SET_INPUT 0 128 8');api.command('RUN_FRAMES 8');api.wait_run_complete(10)
                after=api.command(f'READ_MEM SRAM {symbols["sprites"]} 1')['values'][0]
                assert after>before, 'Bench cursor did not move'
                (out/name/'emulator-verification.json').write_text(json.dumps(dict(passed=True,rom_sha256=profile['sha256'],audio_writes=info['event_total'],spacing=dict(gaps),hardware_tested=False),indent=2)+'\n')
                print('PASS:',name,'PCM pattern, 524 writes/field, sync, midpoint cursor and controller input',flush=True)
            finally:
                try:api.command('QUIT')
                except Exception:pass
                api.close()
                try:proc.wait(5)
                except subprocess.TimeoutExpired:proc.kill();proc.wait()
