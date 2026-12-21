"""Short AVR collision-boundary regression for SPI-read suppression."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/collision-cull'
out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
def section(file,name):
    source=(root/file).read_text();start=source.index('.section .text.'+name+',')
    end=source.find('.section ',start+1)
    return source[start:end if end>=0 else len(source)]
(out/'kernel.S').write_text('#include "nes-cache.h"\n'+section('actor-probes.S','PlayerObstruction')+
    section('actor-probes.S','DiagonalTarget')+section('foreground.S','ActorOverlap')+
    section('foreground.S','DiagonalClearance'))
elf=base+'/build/collision-cull/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-I'+base,'-Os','-g','-fwrapv',
 '-DGAUNTLET_TAS_COMPAT=0','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/collision_cull_test.c',base+'/build/collision-cull/kernel.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu %u %u\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases, (unsigned short)expected, (unsigned short)actual'],
 text=True,capture_output=True,timeout=90)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 15360\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=15360,production_overlap_and_clearance=True,
            cached_y_bytes=256,boundaries=[-16,-15,0,15,16],all_kind_bytes=True,
            ordered_actor_lists=True,diagonals=4)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
