#!/usr/bin/env python3
"""Attribute the emulator's per-instruction cycles using ELF debug lines."""
from pathlib import Path
import argparse,json,subprocess,collections
p=argparse.ArgumentParser();p.add_argument('elf',type=Path);p.add_argument('profile',type=Path);a=p.parse_args()
samples=[s for s in json.loads(a.profile.read_text()) if s['cycles']];pcs=[f"0x{s['pc']*2:x}" for s in samples]
lines=subprocess.check_output(['avr-addr2line','-f','-e',str(a.elf),*pcs],text=True).splitlines();functions=collections.Counter();sources=collections.Counter()
for i,s in enumerate(samples):
 fn,src=lines[i*2:i*2+2];functions[fn]+=s['cycles'];sources[src.split(':')[0].split('/')[-1]]+=s['cycles']
total=sum(functions.values());r=dict(total_cycles=total,sources=[dict(name=n,cycles=c,percent=round(c*100/total,3))for n,c in sources.most_common()],functions=[dict(name=n,cycles=c,percent=round(c*100/total,3))for n,c in functions.most_common(30)])
a.profile.with_suffix('.summary.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(dict(sources=r['sources'][:12],functions=r['functions'][:16]),indent=2))
