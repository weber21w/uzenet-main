"""Real AVR sorted-column restoration groups, call order, guards and ABI."""
from pathlib import Path
import json,os,subprocess,tempfile,shutil
root=Path(__file__).resolve().parents[1];out=root/'tests/build/restore-columns';out.mkdir(parents=True,exist_ok=True)
src=Path(os.environ['CUZEBOX_SOURCE']);stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
def run(a,**kw):
 try:return subprocess.check_output([str(v) for v in a],text=True,**kw)
 except subprocess.CalledProcessError as failure:
  print(failure.output,flush=True);raise
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc','-mmcu=atmega644','-Os','-I'+str(root),'-ffunction-sections','-fdata-sections','-Wl,--gc-sections',root/'tests/avr_restore_columns_test.c',root/'tests/avr_restore_columns_abi.S','-x','assembler-with-cpp',root/'videoModeRcProAm/m18_restore.s','-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
syms={a[2]:int(a[0],16) for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-restore-columns-core-') as temp:
 local=Path(temp)
 for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
 for n in names:shutil.copyfile(src/n,local/n)
 run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),root/'tests/avr_core_runner.c',*[local/n for n in names],'-o',runner])
with tempfile.TemporaryDirectory(prefix='jnb-restore-columns-sd-') as sd:
 report=json.loads(run([runner,blob,*[hex(syms[n]) for n in ('core_result','core_cases','core_clocks')]],cwd=sd))
assert report['result']==165 and report['cases']==171488,report
assert report['clocks'][0]>0 and report['clocks'][1]>0,report
report['direct_spans']=report['clocks'][0];report['c_entry_spans']=report['clocks'][1]
assert report['clocks'][2]>0,report
report['known_spans']=report['clocks'][2]
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)


