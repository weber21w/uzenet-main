"""Compare linked transfer instruction costs; peripheral correctness is tested separately."""
from pathlib import Path
import argparse,hashlib,json,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'))
import sfa_avr_model as avr
p=argparse.ArgumentParser();p.add_argument('--baseline-dir',type=Path,required=True)
p.add_argument('--output',type=Path,default=R/'build/spi18-opt-costs.json');a=p.parse_args()
cpus=[]
for folder in (a.baseline_dir.resolve(),R/'default'):
 avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
 c=avr.AVR('three');c.sym=avr.symbols('three');c.io_read=lambda port:255;c.io_write=lambda port,value:None
 c.hash=hashlib.sha256((folder/'BARBARIN.UZE').read_bytes()).hexdigest();cpus.append(c)
rows=[]
for ready,phase in ((0,0),(1,0),(1,1)):
 for count in range(1,256):
  row=dict(bytes=count,ready=ready,phase=phase)
  for function in ('BarbGraphicsRead','BarbGraphicsWrite'):
   costs=[]
   for c in cpus:
    c.mem[:]=bytes(65536);c.r[:]=[0]*32;c.calls=[];c.stack=[];c.cycles=0
    c.mem[c.sym['walk_ready']]=ready;c.mem[c.sym['sync_phase']]=phase;c.mem[c.sym['sync_pulse']]=252
    c.setword(22,4096);c.setword(20,0x4000);c.r[18]=count
    c.run(c.sym[function],-1);costs.append(c.cycles+4)
   row[function]=dict(before=costs[0],after=costs[1],saved=costs[0]-costs[1])
   assert costs[0]-costs[1]==16,(count,ready,phase,function,costs)
  rows.append(row)
report=dict(passed=True,baseline_sha256=cpus[0].hash,rom_sha256=cpus[1].hash,
            cases=len(rows)*2,cycles_saved_per_transfer=16,rows=rows)
a.output.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k!='rows'}))
