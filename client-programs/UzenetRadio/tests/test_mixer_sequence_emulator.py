#!/usr/bin/env python3
"""Check every actual OCR2A value using an aperiodic full mixer ring.

Unlike alternating bench patterns, this detects missing, repeated, swapped or
clobbered samples across rendered lines, blanking and whole-bank boundaries.
Uses an isolated offline bench ROM; never accesses hardware or network.
"""
import argparse,json,socket,subprocess,sys,tempfile,random
from pathlib import Path
from collections import Counter
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('emulator',type=Path);p.add_argument('emulator_source',type=Path)
p.add_argument('bench',type=Path);p.add_argument('output',type=Path)
a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(a.emulator_source.resolve()/'tools'))
from cuzebox_api import CUzeBoxApi
symbols={}
for line in (a.bench/'symbols.txt').read_text().splitlines():
    f=line.split()
    if len(f)==3:symbols[f[2]]=int(f[0],16)&4095
rng=random.Random(0x31440)
pattern=bytes(rng.randrange(16,240) for _ in range(792))
with socket.socket() as sock:
    sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
with tempfile.TemporaryDirectory() as temp:
    cfg=Path(temp)/'cfg'
    cfg.write_text('ResidentBootloader=0\nRenderPath=3\nSerialRoute="0"\nEspEmulationModel="0"\n')
    with (a.output/'emulator.log').open('w') as log:
        proc=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--config',str(cfg),'--api-port',str(port),str((a.bench/'UN_RADIO.UZE').resolve())],cwd=temp,stdout=log,stderr=log)
        api=CUzeBoxApi(port=port)
        try:
            api.wait_ready(20);api.command('RUN_FRAMES 60');api.wait_run_complete(20)
            address=symbols['mix_buf'];offset=0
            while offset<len(pattern):
                n=min(64,len(pattern)-offset,4096-((address+offset)&4095))
                api.command(f'WRITE_MEM SRAM {(address+offset)&4095} '+' '.join(map(str,pattern[offset:offset+n])))
                offset+=n
            api.command('AUDIO_DEBUG ENABLE');api.command('AUDIO_DEBUG CLEAR')
            api.command('RUN_FRAMES 4');api.wait_run_complete(20)
            info=api.command('AUDIO_DEBUG STATUS');events=[]
            for seq in range(info['first_seq'],info['first_seq']+info['count'],128):
                events+=api.command(f'AUDIO_DEBUG READ {seq} 128')['events']
            assert all(z['seq']==x['seq']+1 for x,z in zip(events,events[1:])), 'Incomplete API trace'
            (a.output/'writes.json').write_text(json.dumps(events,indent=2)+'\n')
            # A prefetched sample from before the SRAM injection may be first.
            values=bytes(e['value'] for e in events)[3:]
            doubled=pattern*2;start=doubled.find(values[:16])
            assert 0<=start<len(pattern),('No unique sample alignment',values[:16])
            errors=[dict(i=i,expected=pattern[(start+i)%len(pattern)],actual=v,pc=events[i+3]['pc'],row=events[i+3]['row']) for i,v in enumerate(values) if v!=pattern[(start+i)%len(pattern)]]
            gaps=Counter((z['cycle']-x['cycle'])&0xffffffff for x,z in zip(events,events[1:]))
            report=dict(passed=not errors,samples=len(values),start=start,errors=errors[:20],gaps=dict(gaps),pcs=dict(Counter(e['pc'] for e in events)))
            (a.output/'result.json').write_text(json.dumps(report,indent=2)+'\n')
            assert not errors,report
            assert set(gaps)<=set(range(603,611)),report
            print('PASS: aperiodic full-ring sample sequence, visible/blanking/VSYNC and bank wraps',report,flush=True)
        finally:
            try:api.command('QUIT')
            except Exception:pass
            api.close()
            try:proc.wait(5)
            except subprocess.TimeoutExpired:proc.kill();proc.wait()
