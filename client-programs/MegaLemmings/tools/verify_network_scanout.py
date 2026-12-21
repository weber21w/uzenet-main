#!/usr/bin/env python3
"""Check linked constant-time UART receive and preserved scanline phases."""
from pathlib import Path
import hashlib,json
import re
import copy
import avr_model as avr

root=Path(__file__).resolve().parents[1]
out=root/'default/network-validation'
symbols={v[-1]:int(v[0],16) for line in (out/'MEGALEMM.sym').read_text().splitlines()
         if len(v:=line.split())==3}
base=symbols['un_uart']&65535
cases=0
timings=set()
template=avr.AVR(None)
for phase in (0,1,5,6,7):
    for head in range(32):
        for free in range(32):
            for status in (0,128,136,144,132):
                cpu=copy.copy(template);cpu.mem=bytearray(65536)
                cpu.r=list(range(32));cpu.r[1]=0
                before=cpu.r.copy()
                tail=(head+free+1)&31
                cpu.mem[base+34]=phase;cpu.mem[base+35]=1;cpu.mem[base+37]=15
                cpu.mem[symbols['linkNetworkEnabled']&65535]=int(phase!=0)
                cpu.mem[base+42]=head;cpu.mem[base+43]=tail
                cpu.mem[0xc0]=status;cpu.mem[0xc6]=0x7d
                cpu.calls=[0]
                cpu.run(symbols['NetworkUartLine'],0)
                timings.add(cpu.cycles)
                assert cpu.cycles==88,(phase,head,free,status,cpu.cycles)
                assert all(cpu.r[r]==before[r] for r in (1,18,19,20,30,31))
                if phase and status&128:
                    assert cpu.mem[base+42]==((head+1)&31 if free else head)
                    assert (cpu.mem[base+34]==7)==bool(phase==7 or not free or status&0x1c)
                    if free:assert cpu.mem[base+46+head]==0x7d
                    if free<=15 or status&0x1c:assert cpu.mem[base+35]==0
                else:assert cpu.mem[base+42]==head
                cases+=1
print('PASS:',cases,'linked UART receive cases, body cycles:',sorted(timings))
(out/'scanout-results.json').write_text(json.dumps(dict(passed=True,uart_cases=cases,body_cycles=88,
    scanline_call_cycles=91,registers_preserved=True,
    rom_sha256=hashlib.sha256((root/'default/MEGALEMM.uze').read_bytes()).hexdigest()),indent=2)+'\n')
