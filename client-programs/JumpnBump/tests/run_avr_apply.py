"""Real AVR world application validation, ordered mutations/SFX, guards and ABI."""
from pathlib import Path
import argparse,json,os,subprocess,tempfile,shutil
parser=argparse.ArgumentParser();parser.add_argument('--legacy',action='store_true');args=parser.parse_args()
root=Path(__file__).resolve().parents[1];out=root/('tests/build/apply-legacy' if args.legacy else 'tests/build/apply-audio');out.mkdir(parents=True,exist_ok=True)
src=Path(os.environ['CUZEBOX_SOURCE']);stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc',f'-DJNB_AUDIO={int(not args.legacy)}','-mmcu=atmega644','-Os','-I'+str(root),'-ffunction-sections','-fdata-sections','-Wl,--gc-sections',root/'tests/avr_apply_test.c',root/'tests/avr_core_abi.S',root/'tests/avr_apply_abi.S',root/'network/jnb_apply.S','-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
syms={a[2]:int(a[0],16) for l in run(['avr-nm',elf]).splitlines() if len(a:=l.split())==3}
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];runner=out/'runner'
with tempfile.TemporaryDirectory(prefix='jnb-stream-pack-core-') as temp:
 local=Path(temp)
 for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
 for n in names:shutil.copyfile(src/n,local/n)
 run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),root/'tests/avr_core_runner.c',*[local/n for n in names],'-o',runner])
with tempfile.TemporaryDirectory(prefix='jnb-stream-pack-sd-') as sd:
 # Full player snapshots at every sound callback make this oracle more
 # expensive than the smaller CPU carts. Preserve every case and check.
 report=json.loads(run([runner,blob,*[hex(syms[n]) for n in ('core_result','core_cases','core_clocks')]],cwd=sd,
     env={**os.environ,'JNB_AVR_STEPS':os.environ.get('JNB_AVR_STEPS','16000000')}))
assert report['result']==165 and report['cases']==369968,report
assert report['clocks'][0]<report['clocks'][1],report
assert all(report['clocks'][i]>0 for i in range(2,6)),report
report['result_counts']={name:report['clocks'][2+i] for i,name in enumerate(('stale','applied','bad_spring','bad_player'))}
report['timed_worlds']=4096
report['player_bytes']=19 if args.legacy else 14
report['assembly_mean_cycles_with_wrapper']=report['clocks'][0]/4096
report['reference_mean_cycles_with_wrapper']=report['clocks'][1]/4096
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
