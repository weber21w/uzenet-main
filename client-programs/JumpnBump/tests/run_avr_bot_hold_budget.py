"""Measure exact bot-hold assembly, checking equivalent writes and matched overhead."""
from pathlib import Path
import argparse,hashlib,json,shutil,subprocess,sys,tempfile
root=Path(__file__).resolve().parents[1];sys.path.insert(0,str(root/'tools'));import cuex_source
parser=argparse.ArgumentParser();parser.add_argument('--reference-directory',type=Path,required=True);parser.add_argument('--output',type=Path,required=True);parser.add_argument('--audio',type=int,choices=[0,1],default=1);parser.add_argument('--navigation',type=int,choices=[0,1],default=1);args=parser.parse_args()
reference=args.reference_directory.resolve();assert reference.is_relative_to(root)
out=args.output.resolve();out.mkdir(parents=True,exist_ok=True);(out/'results.json').write_text('{"passed":false}\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
sources=[reference/'jnb_bot.S',root/'gameplay/jnb_bot.S']
for label,path in zip(['Before','After'],sources):
    source=path.read_text();start=source.index('.section .text.JnbBotHold');end=source.index('.size JnbBotHold,.-JnbBotHold',start)+len('.size JnbBotHold,.-JnbBotHold')
    function=source[start:end].replace('JnbBotHold','Hold'+label)
    function+='\n.text\n.global MeasureHold'+label+'\nMeasureHold'+label+':\n'
    function+=' sts _SFR_MEM_ADDR(TCNT1H),r1\n sts _SFR_MEM_ADDR(TCNT1L),r1\n call Hold'+label+'\n sts hold_value,r24\n lds r24,_SFR_MEM_ADDR(TCNT1L)\n lds r25,_SFR_MEM_ADDR(TCNT1H)\n ret\n'
    (out/(label+'.S')).write_text('#include "jnb_core_abi.h"\n#include <avr/io.h>\n'+function)
stub=out/'stub';(stub/'SDL2').mkdir(parents=True,exist_ok=True);(stub/'SDL2/SDL.h').write_text('/* CPU only */\n');shutil.copyfile(root/'tests/stubs/uzebox.h',stub/'uzebox.h')
flags=['-mmcu=atmega644','-Os','-fsigned-char','-ffunction-sections','-fdata-sections','-DJNB_REAL_BUTTONS=1',f'-DJNB_AUDIO={args.audio}',f'-DJNB_BOT_NAV={args.navigation}','-I'+str(stub),'-I'+str(root),'-I'+str(root/'gameplay')]
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc',*flags,'-Wl,--gc-sections',root/'tests/avr_bot_hold_budget.c',out/'Before.S',out/'After.S','-o',elf]);run(['avr-objcopy','-O','binary',elf,blob])
symbols={a[2]:int(a[0],16) for line in run(['avr-nm',elf]).splitlines() if len(a:=line.split())==3}
src=cuex_source.select();names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];record=cuex_source.fingerprint(src,names)
with tempfile.TemporaryDirectory(prefix='jnb-hold-core-') as tmp:
    local=Path(tmp)
    for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
    for name in names:shutil.copyfile(src/name,local/name)
    runner=out/'runner';run(['cc','-O2','-w','-I'+str(stub),'-I'+str(local),root/'tests/avr_core_runner.c',*[local/name for name in names],'-o',runner])
    with tempfile.TemporaryDirectory(prefix='jnb-hold-sd-') as sd:
        data=json.loads(run([runner,blob,*[hex(symbols[name]) for name in ['core_result','core_cases','core_clocks']]],cwd=sd))
cuex_source.unchanged(src,record);assert data['result']==165 and data['cases']==131072,data
c=data['clocks'];histogram={str(saving):c[8+saving] for saving in range(10)}
assert sum(histogram.values())==131072 and c[0]-c[1]==sum(int(k)*v for k,v in histogram.items())
data.update(passed=True,audio_layout=args.audio,navigation=args.navigation,before={'mean_cycles':c[0]/131072,'minimum_cycles':c[2],'maximum_cycles':c[3]},after={'mean_cycles':c[1]/131072,'minimum_cycles':c[4],'maximum_cycles':c[5]},
    savings={'mean_cycles':(c[0]-c[1])/131072,'minimum_cycles':c[6],'maximum_cycles':c[7],'histogram':histogram},
    scope='All pad/state bytes with each enable flag, deterministic hold/roam timer bytes. Actual AVR without interrupts, identical absolute CALL/Timer1/result-store wrappers included. Exact before/after player/timer/result and array-guard comparisons; independent scalar/ABI coverage is separate.',
    cuex=record,source_sha256={str(p.relative_to(root)):sha(p) for p in [*sources,root/'tests/avr_bot_hold_budget.c',Path(__file__)]})
(out/'results.json').write_text(json.dumps(data,indent=2)+'\n');print(json.dumps({k:v for k,v in data.items() if k not in ['cuex','source_sha256','clocks']},indent=2))
