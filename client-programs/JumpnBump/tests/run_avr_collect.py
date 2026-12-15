"""Original C strip collector versus assembly on the real AVR CPU."""
from pathlib import Path
import argparse,hashlib,json,subprocess,tempfile,shutil,sys
parser=argparse.ArgumentParser();parser.add_argument('--output',type=Path);args=parser.parse_args()
root=Path(__file__).resolve().parents[1];out=(args.output or root/'tests/build/collect62-unit').resolve();out.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(root/'tools'));import cuex_source
src=cuex_source.select();stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
(out/'results.json').write_text('{"passed":false}\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc','-mmcu=atmega644','-Os','-fsigned-char','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',root/'tests/avr_collect_test.c',root/'tests/avr_collect_abi.S','-x','assembler-with-cpp',root/'videoModeRcProAm/m18_collect.s','-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
syms={a[2]:int(a[0],16) for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];record=cuex_source.fingerprint(src,names);runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-collect-core-') as temp:
    local=Path(temp)
    for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
    for n in names:shutil.copyfile(src/n,local/n)
    run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),root/'tests/avr_core_runner.c',*[local/n for n in names],'-o',runner])
with tempfile.TemporaryDirectory(prefix='jnb-collect-sd-') as sd:
    report=json.loads(run([runner,blob,*[hex(syms[n]) for n in ('core_result','core_cases','core_clocks')]],cwd=sd))
cuex_source.unchanged(src,record)
assert report['result']==165 and report['cases']==335649,report
report.update(passed=True,cuex=record,production_sha256=hashlib.sha256((root/'videoModeRcProAm/m18_collect.s').read_bytes()).hexdigest())
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items() if k!='cuex'}),flush=True)
