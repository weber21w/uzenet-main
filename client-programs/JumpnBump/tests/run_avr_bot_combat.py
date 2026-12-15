"""Compare measured hop counts and committed reactions with the former policy."""
from pathlib import Path
import hashlib,json,shutil,subprocess,sys,tempfile
root=Path(__file__).resolve().parents[1];sys.path.insert(0,str(root/'tools'));import cuex_source
out=root/'tests/build/features72-combat';out.mkdir(parents=True,exist_ok=True)
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
stub=out/'stub';(stub/'SDL2').mkdir(parents=True,exist_ok=True);(stub/'SDL2/SDL.h').write_text('/* CPU only */\n');shutil.copyfile(root/'tests/stubs/uzebox.h',stub/'uzebox.h')
src=cuex_source.select();names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];record=cuex_source.fingerprint(src,names);reports={}
with tempfile.TemporaryDirectory(prefix='jnb-combat-core-') as tmp:
    local=Path(tmp)
    for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
    for name in names:shutil.copyfile(src/name,local/name)
    runner=out/'runner';run(['cc','-O2','-w','-I'+str(stub),'-I'+str(local),root/'tests/avr_core_runner.c',*[local/name for name in names],'-o',runner])
    for new in [0,1]:
        source=root/'gameplay' if new else root/'tests/build/features72-reference71';elf=out/f'test-{new}.elf';blob=elf.with_suffix('.bin')
        run(['avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-DJNB_REAL_BUTTONS=1','-DJNB_AUDIO=1','-DJNB_BOT_NAV=1',f'-DNEW_COMBAT={new}','-I'+str(stub),'-I'+str(root),'-I'+str(root/'gameplay'),root/'tests/avr_bot_combat_test.c',source/'jnb_bot.S',source/'jnb_bot_nav.S','-o',elf]);run(['avr-objcopy','-O','binary',elf,blob])
        symbols={a[2]:int(a[0],16) for line in run(['avr-nm',elf]).splitlines() if len(a:=line.split())==3}
        with tempfile.TemporaryDirectory(prefix='jnb-combat-sd-') as sd:
            report=json.loads(run([runner,blob,*[hex(symbols[n]) for n in ['core_result','core_cases','core_clocks']]],cwd=sd))
        assert report['result']==165 and report['cases']==76452,report
        reports['after' if new else 'before']={'cases':report['cases'],'combat_hops_per_65536_seeds':report['clocks'][0],'countersteering_during_10912_active_intentions':report['clocks'][1]}
cuex_source.unchanged(src,record)
reports.update(passed=True,cuex=record,source_sha256={name:hashlib.sha256((root/name).read_bytes()).hexdigest() for name in ['gameplay/jnb_bot_nav.S','tests/avr_bot_combat_test.c','tests/run_avr_bot_combat.py','tests/build/features72-reference71/jnb_bot_nav.S']})
(out/'results.json').write_text(json.dumps(reports,indent=2)+'\n');print(json.dumps({k:v for k,v in reports.items() if k not in ['cuex','source_sha256']},indent=2))
