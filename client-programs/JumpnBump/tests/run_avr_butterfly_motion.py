"""Execute the real motion helper against an independent scalar AVR model."""
from pathlib import Path
import hashlib,json,shutil,subprocess,sys,tempfile
root=Path(__file__).resolve().parents[1];sys.path.insert(0,str(root/'tools'));import cuex_source
out=root/'tests/build/butterfly73-motion';out.mkdir(parents=True,exist_ok=True)
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
text=(root/'JumpnBump.c').read_text();text=text.split('const u8 ban_map[',1)[1].split('};',1)[0]
(out/'map.c').write_text('#include <stdint.h>\n#include <avr/pgmspace.h>\n#define MAP_H 17\n#define MAP_W 22\ntypedef uint8_t u8;\nconst u8 ban_map['+text+'};\n')
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',root/'tests/avr_butterfly_motion_test.c',root/'tests/avr_core_abi.S',root/'gameplay/jnb_butterfly_motion.s',root/'gameplay/jnb_core.S',out/'map.c','-o',elf])
run(['avr-objcopy','-O','binary',elf,blob]);symbols={a[2]:int(a[0],16) for line in run(['avr-nm',elf]).splitlines() if len(a:=line.split())==3}
src=cuex_source.select();names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];record=cuex_source.fingerprint(src,names)
with tempfile.TemporaryDirectory(prefix='jnb-butterfly-motion-') as tmp:
 local=Path(tmp);stub=local/'stub/SDL2';stub.mkdir(parents=True);(stub/'SDL.h').write_text('/* CPU only */\n')
 for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
 for name in names:shutil.copyfile(src/name,local/name)
 runner=out/'runner';run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),root/'tests/avr_core_runner.c',*[local/name for name in names],'-o',runner])
 with tempfile.TemporaryDirectory(prefix='jnb-motion-sd-') as sd:report=json.loads(run([runner,blob,*[hex(symbols[n]) for n in ['core_result','core_cases','core_clocks']]],cwd=sd))
cuex_source.unchanged(src,record);assert report['result']==165 and report['cases']==100000,report
report.update(passed=True,cuex=record,source_sha256={name:hashlib.sha256((root/name).read_bytes()).hexdigest() for name in ['gameplay/jnb_butterfly_motion.s','tests/avr_butterfly_motion_test.c','tests/run_avr_butterfly_motion.py']})
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS 100000 motion, boundary, collision, pause, direction and ABI cases')
