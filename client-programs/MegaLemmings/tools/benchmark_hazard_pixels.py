#!/usr/bin/env python3
"""Compare linked assembly with the separately compiled isolated C worker.

Build tools/hazard_pixel_reference.c with AVR GCC 7.3 -Os -nostdlib first.
This is a worker comparison, not a measurement of whole-frame performance.
"""
import copy,json
from pathlib import Path
import avr_model as avr

root=Path(__file__).resolve().parents[1]
out=root/'default/assembly-hazard-pixels-validation'
sym={v[-1]:int(v[0],16)&65535 for line in (root/'default/network-validation/MEGALEMM.sym').read_text().splitlines() if len(v:=line.split())==3}
assembly=avr.AVR(None)
original=avr.artifact
avr.artifact=lambda profile,suffix:out/('reference'+suffix)
reference=avr.AVR(None)
avr.artifact=original
cases=[]
for phase in range(4):
    for y in range(8):
        for fill in (0,0x11,0x12,0x21,0xfe):
            for records in ([(0,96)],[(128,96)],[(i*12|(128 if i&1 else 0),12) for i in range(8)]):
                runs=[]
                for model,start in ((reference,0),(assembly,sym['World_AnimateHazardRuns'])):
                    cpu=copy.copy(model);cpu.r=[0]*32;cpu.mem=bytearray(65536)
                    cpu.calls=[65535];cpu.stack=[];cpu.cycles=0;cpu.c=cpu.z=cpu.s=cpu.t=0
                    cpu.mem[0x700:0x730]=bytes([fill]*48)
                    cpu.mem[0x780:0x780+len(records)*2]=bytes(v for pair in records for v in pair)
                    cpu.setword(24,0x700);cpu.r[22]=y;cpu.r[20]=phase
                    cpu.setword(18,0x780);cpu.r[16]=len(records)
                    cpu.run(start,65535)
                    assert not cpu.stack and not cpu.calls
                    runs.append((cpu.cycles,cpu.mem))
                assert runs[0][1]==runs[1][1],(phase,y,fill,records)
                cases.append(dict(phase=phase,y=y,fill=fill,records=len(records),
                    c_cycles=runs[0][0],assembly_cycles=runs[1][0],saved=runs[0][0]-runs[1][0]))
report=dict(passed=True,cases=len(cases),scope='isolated C worker vs linked assembly; no SPI or raster',
    minimum_cycles_saved=min(v['saved'] for v in cases),maximum_cycles_saved=max(v['saved'] for v in cases),
    total_c_cycles=sum(v['c_cycles'] for v in cases),total_assembly_cycles=sum(v['assembly_cycles'] for v in cases))
(out/'worker-benchmark.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
