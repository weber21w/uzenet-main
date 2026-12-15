"""All CRC accumulator/byte pairs plus the transport's internal ABI on AVR."""
from pathlib import Path
import json,os,subprocess,tempfile,shutil
root=Path(__file__).resolve().parents[1];out=root/'tests/build/crc';out.mkdir(parents=True,exist_ok=True)
src=Path(os.environ['CUZEBOX_SOURCE']);stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
transport=out/'transport.S';elf=out/'test.elf';blob=out/'test.bin'
run(['python3',root/'tools/build_transport.py',root.parents[1]/'custom-firmware/client/un_minimal_avr.S',transport])
run(['avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',root/'tests/avr_crc_test.c',root/'tests/avr_crc_abi.S',transport,'-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
syms={a[2]:int(a[0],16) for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
# Audit the complete fixed-cost body, including RET. These instructions use
# no stack and have no data-dependent branches; LPM costs three clocks.
import re
body=run(['avr-objdump','-d',elf]).split('<JnbCrc8>:',1)[1].split('\n\n',1)[0]
ops=[]
for line in body.splitlines():
 match=re.match(r'\s*[0-9a-f]+:\s+(?:[0-9a-f]{2}\s+)+\s*([a-z]+)\b',line)
 if match:
  ops.append(match[1])
  if match[1]=='ret':break
assert ops==['eor','movw','mov','ldi','subi','sbci','lpm','movw','ret'],ops
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-crc-core-') as temp:
 local=Path(temp)
 for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
 for n in names:shutil.copyfile(src/n,local/n)
 run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),root/'tests/avr_core_runner.c',*[local/n for n in names],'-o',runner])
with tempfile.TemporaryDirectory(prefix='jnb-crc-sd-') as sd:
 report=json.loads(run([runner,blob,*[hex(syms[n]) for n in ('core_result','core_cases','core_clocks')]],cwd=sd))
assert report['result']==165 and report['cases']==65536,report
report['crc_body_cycles_including_ret']=14
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
