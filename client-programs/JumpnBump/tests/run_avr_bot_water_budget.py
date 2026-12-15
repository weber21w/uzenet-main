"""Measure three simultaneous decisions across every team mask and wet state."""
from pathlib import Path
import argparse,hashlib,json,shutil,subprocess,sys,tempfile
root=Path(__file__).resolve().parents[1];sys.path.insert(0,str(root/'tools'));import cuex_source
parser=argparse.ArgumentParser();parser.add_argument('--reference-directory',type=Path);parser.add_argument('--output',type=Path,required=True);args=parser.parse_args()
out=args.output.resolve();out.mkdir(parents=True,exist_ok=True);(out/'results.json').write_text('{"passed":false}\n')
source=args.reference_directory.resolve() if args.reference_directory else root/'gameplay'
assert source.is_relative_to(root)
stub=out/'stub';(stub/'SDL2').mkdir(parents=True,exist_ok=True);(stub/'SDL2/SDL.h').write_text('/* CPU only */\n')
shutil.copyfile(root/'tests/stubs/uzebox.h',stub/'uzebox.h')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
flags=['-mmcu=atmega644','-Os','-fsigned-char','-ffunction-sections','-fdata-sections','-DJNB_REAL_BUTTONS=1','-DJNB_AUDIO=1','-DJNB_BOT_NAV=1','-I'+str(stub),'-I'+str(root),'-I'+str(root/'gameplay')]
inputs=[root/'tests/avr_bot_water_budget.c',*[root/'gameplay'/name for name in ['jnb_core.S','jnb_motion.S','jnb_physics.S','jnb_step.S','jnb_input.S','jnb_dispatch.S','jnb_collision.S']],source/'jnb_bot.S',source/'jnb_bot_nav.S']
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc',*flags,'-Wl,--gc-sections',*inputs,'-o',elf]);run(['avr-objcopy','-O','binary',elf,blob])
symbols={a[2]:int(a[0],16) for line in run(['avr-nm',elf]).splitlines() if len(a:=line.split())==3}
src=cuex_source.select();names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];record=cuex_source.fingerprint(src,names)
with tempfile.TemporaryDirectory(prefix='jnb-wet-budget-core-') as tmp:
    local=Path(tmp)
    for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
    for name in names:shutil.copyfile(src/name,local/name)
    runner=out/'runner';run(['cc','-O2','-w','-I'+str(stub),'-I'+str(local),root/'tests/avr_core_runner.c',*[local/name for name in names],'-o',runner])
    with tempfile.TemporaryDirectory(prefix='jnb-wet-budget-sd-') as sd:
        data=json.loads(run([runner,blob,*[hex(symbols[name]) for name in ['core_result','core_cases','core_clocks']]],cwd=sd))
cuex_source.unchanged(src,record)
assert data['result']==165 and data['cases']==49152,data
data.update(passed=True,phases={name:{'scenes':16384,'input_peak_cycles':data['clocks'][i*3],'physics_peak_cycles':data['clocks'][i*3+1],'combined_peak_cycles':data['clocks'][i*3+2]} for i,name in enumerate(['cold','wet_walking','wet_jumping'])},
    scope='Headless AVR cycles, no interrupts; one human and three bots. Every 8-bit team assignment, 64 seeds, cold decisions or active walking/jumping intentions below the water ledge. Peak combined cost is measured per scene, not summed from unrelated maxima.',
    cuex=record,source_sha256={str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in [*inputs,source/'jnb_bot_routes.inc',root/'tests/bot_nav_fixture_points.h',Path(__file__)]})
(out/'results.json').write_text(json.dumps(data,indent=2)+'\n');print(json.dumps({k:v for k,v in data.items() if k not in ['cuex','source_sha256','clocks']},indent=2))
