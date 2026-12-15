"""Exhaustive AVR line estimator and modeled wait/pump policy differential."""
from pathlib import Path
import argparse,json,os,subprocess,tempfile,shutil
parser=argparse.ArgumentParser();parser.add_argument('--legacy',action='store_true');args=parser.parse_args()
root=Path(__file__).resolve().parents[1];out=root/('tests/build/frame53-prep-legacy' if args.legacy else 'tests/build/frame53-prep');out.mkdir(parents=True,exist_ok=True)
src=Path(os.environ['CUZEBOX_SOURCE']);stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
def run(a,**kw):
 try:return subprocess.check_output([str(v) for v in a],text=True,**kw)
 except subprocess.CalledProcessError as e:print(e.output,flush=True);raise
elf=out/'test.elf';blob=out/'test.bin'
flags=['-mmcu=atmega644','-Os','-mcall-prologues','-ffunction-sections','-fdata-sections','-I'+str(root),'-DJNB_ASM_GAME=1','-DJNB_MODE18=1','-DJNB_UZENET=1',f'-DJNB_STRICT_PREP={int(not args.legacy)}','-DJNB_PREP_ADMIT_LINES=90']
run(['avr-gcc',*flags,'-Wl,--gc-sections',root/'tests/avr_prep_test.c',root/'tests/avr_prep_abi.S',root/'tests/avr_core_abi.S',root/'gameplay/jnb_prep.S','-o',elf])
run(['avr-objcopy','-O','binary',elf,blob]);syms={a[2]:int(a[0],16) for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
text_bytes,data_bytes,bss_bytes=map(int,run(['avr-size',elf]).splitlines()[-1].split()[:3])
assert data_bytes+bss_bytes<=3500,(data_bytes,bss_bytes)
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-prep-core-') as temp:
 local=Path(temp)
 for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
 for n in names:shutil.copyfile(src/n,local/n)
 run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),root/'tests/avr_core_runner.c',*[local/n for n in names],'-o',runner])
with tempfile.TemporaryDirectory(prefix='jnb-prep-sd-') as sd:report=json.loads(run([runner,blob,*[hex(syms[n]) for n in ('core_result','core_cases','core_clocks')]],cwd=sd))
assert report['result']==165 and report['cases']==270336,report
report.update(legacy=args.legacy,static_sram_bytes=data_bytes+bss_bytes,line_estimator_cases=262144,wait_cases=4096,timed_calls=4096,assembly_mean_cycles_with_wrapper=report['clocks'][0]/4096,reference_mean_cycles_with_wrapper=report['clocks'][1]/4096)
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
