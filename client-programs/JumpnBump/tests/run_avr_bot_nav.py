"""Differential route-policy/ABI test on the current CUEX AVR CPU."""
from pathlib import Path
import argparse,hashlib,json,shutil,subprocess,sys,tempfile
root=Path(__file__).resolve().parents[1];sys.path.insert(0,str(root/'tools'))
import cuex_source
parser=argparse.ArgumentParser();parser.add_argument('--output',type=Path);args=parser.parse_args()
src=cuex_source.select();build=json.loads((root/'official-rom.json').read_text())['build'];out=(args.output or root/f'tests/build/bot-nav{build}-unit').resolve();out.mkdir(parents=True,exist_ok=True)
stub=out/'stub';(stub/'SDL2').mkdir(parents=True,exist_ok=True)
(stub/'SDL2/SDL.h').write_text('/* CPU only */\n');shutil.copyfile(root/'tests/stubs/uzebox.h',stub/'uzebox.h')
(out/'results.json').write_text('{"passed":false}\n')
(out/'call.s').write_text('.text\n.global NavCall,NavHoldCall,NavNearestCall\nNavCall:\n call JnbBotDecide\n sts nav_pad,r24\n ret\nNavHoldCall:\n call JnbBotHold\n sts nav_pad,r24\n ret\nNavNearestCall:\n call JnbBotNearest\n sts nav_pad,r24\n ret\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
flags=['-mmcu=atmega644','-Os','-fsigned-char','-ffunction-sections','-fdata-sections','-DJNB_REAL_BUTTONS=1','-DJNB_AUDIO=1','-DJNB_BOT_NAV=1','-I'+str(stub),'-I'+str(root)]
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc',*flags,'-Wl,--gc-sections',root/'tests/avr_bot_nav_test.c',root/'tests/avr_core_abi.S',out/'call.s',
     root/'gameplay/jnb_bot.S',root/'gameplay/jnb_bot_nav.S','-o',elf])
run(['avr-objcopy','-O','binary',elf,blob])
symbols={a[2]:int(a[0],16) for line in run(['avr-nm',elf]).splitlines() if len(a:=line.split())==3}
assert symbols['jnb_nav_routes']<65536 and symbols['jnb_nav_points']<65536
names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];record=cuex_source.fingerprint(src,names)
with tempfile.TemporaryDirectory(prefix='jnb-nav-unit-core-') as tmp:
    local=Path(tmp)
    for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
    for name in names:shutil.copyfile(src/name,local/name)
    runner=out/'runner'
    run(['cc','-O2','-w','-I'+str(stub),'-I'+str(local),root/'tests/avr_core_runner.c',*[local/name for name in names],'-o',runner])
    with tempfile.TemporaryDirectory(prefix='jnb-nav-unit-sd-') as sd:
        report=json.loads(run([runner,blob,*[hex(symbols[n]) for n in ['core_result','core_cases','core_clocks']]],cwd=sd))
cuex_source.unchanged(src,record)
assert report['result']==165 and report['cases']==330816,report
report.update(passed=True,cuex=record,source_sha256={name:hashlib.sha256((root/name).read_bytes()).hexdigest() for name in ['gameplay/jnb_bot_nav.S','gameplay/jnb_bot.S','gameplay/jnb_bot_routes.inc','gameplay/jnb_bot_nav_ref.inc','tests/avr_bot_nav_test.c','tests/run_avr_bot_nav.py']})
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS',report['cases'],'AVR route policy/ABI cases')
