"""Exercise the serial controller pins in CUzeBox, using the one shared EXE.

Both firmware fixtures replace SoftReset with a register marker + RET, solely
so the reset chord can be tested without rebooting the emulator.
"""
import hashlib,json,shutil,struct,zlib
from emulator_calls import Calls,ROOT
OUT=ROOT/'build/kernel-pad'
def fixture(source,folder):
 folder.mkdir(parents=True,exist_ok=True)
 shutil.copy2(source/'Gauntlet.sym',folder/'Gauntlet.sym')
 sym={v[2]:int(v[0],16) for line in (source/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
 data=bytearray((source/'GAUNT128.UZE').read_bytes());struct.pack_into('<HH',data,512+sym['SoftReset'],0xea35,0x9508)
 size=struct.unpack_from('<I',data,8)[0];struct.pack_into('<I',data,334,zlib.crc32(data[512:512+size]));(folder/'GAUNT128.UZE').write_bytes(data)
def translated(raw):return (raw&252)|((raw>>1)&1)|((raw&1)<<8)
def run(source,tag,new,reference=None):
 folder=OUT/(tag+'-firmware');fixture(source,folder);rows=[]
 with Calls(folder,OUT/(tag+'-calls')) as c:
  c.api.raw_controller_input=True
  c.api.command('WRITE_MEM IO 95 0')
  # Enumerate all byte values on both ports with a different simultaneous
  # pattern; repeat with high SNES buttons set, which must be ignored.
  for n in range(512):
   a=(n&255)|(0x0f00 if n&256 else 0);b=((n*73+19)&255)|(0x0900 if n&256 else 0)
   c.api.command(f'SET_INPUT 0 {a} 300');c.api.command(f'SET_INPUT 1 {b} 300')
   c.api.command('WRITE_REG R19 0')
   _,cycles=c.call('ReadControllers')
   reset=c.api.command('READ_REGS')['regs'][19]==165
   actual=[int.from_bytes(c.api.memory('SRAM',c.sym[name],2),'little') for name in ('joypad1_status_lo','joypad2_status_lo')]
   # CUzeBox resolves contradictory direction pairs. The original reader
   # supplies the physical-state oracle after that emulator policy.
   physical=reference[n]['actual'] if new else actual
   expected_reset=any((v&255)==15 for v in physical) if new else any(v==15 for v in physical)
   assert reset==expected_reset,(tag,n,a,b,reset)
   if not reset:
    if new:
     expected=[translated(v) for v in physical]
     assert actual==expected,(tag,n,a,b,actual,expected)
    else:assert [v&15 for v in actual]==[a&15,b&15]
   rows.append(dict(p1=a,p2=b,cycles=cycles,reset=reset,actual=actual))
  return rows
before=run(OUT/'before','before',False);after=run(ROOT/'default','after',True,before)
savings=[a['cycles']-b['cycles'] for a,b in zip(before,after) if not a['reset'] and not b['reset']]
report=dict(passed=True,cases_per_build=len(after),cycles_saved_min=min(savings),cycles_saved_max=max(savings),before=before,after=after)
(OUT/'controllers.json').write_text(json.dumps(report,indent=2)+'\n');print({k:v for k,v in report.items() if k not in ('before','after')})
