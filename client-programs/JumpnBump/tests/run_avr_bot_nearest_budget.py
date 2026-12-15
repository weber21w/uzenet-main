"""Measure every byte-coordinate nearest call before/after, on the actual AVR CPU."""
from pathlib import Path
import argparse,hashlib,json,shutil,subprocess,sys,tempfile
root=Path(__file__).resolve().parents[1];sys.path.insert(0,str(root/'tools'));import cuex_source
parser=argparse.ArgumentParser();parser.add_argument('--reference-directory',type=Path,required=True);parser.add_argument('--output',type=Path,required=True);args=parser.parse_args()
reference=args.reference_directory.resolve();assert reference.is_relative_to(root)
out=args.output.resolve();out.mkdir(parents=True,exist_ok=True);(out/'results.json').write_text('{"passed":false}\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
sources=[reference/'jnb_bot_nav.S',root/'gameplay/jnb_bot_nav.S']
for label,path in zip(['Before','After'],sources):
    source=path.read_text();start=source.index('.section .text.JnbBotNearest');end=source.index('.size JnbBotNearest,.-JnbBotNearest',start)+len('.size JnbBotNearest,.-JnbBotNearest')
    function=source[start:end].replace('JnbBotNearest','Nearest'+label)
    # Identical wrappers use absolute CALL and identical timer instructions.
    function+='\n#include <avr/io.h>\n.text\n.global MeasureNearest'+label+'\nMeasureNearest'+label+':\n'
    function+=' sts _SFR_MEM_ADDR(TCNT1H),r1\n sts _SFR_MEM_ADDR(TCNT1L),r1\n call Nearest'+label+'\n lds r24,_SFR_MEM_ADDR(TCNT1L)\n lds r25,_SFR_MEM_ADDR(TCNT1H)\n ret\n'
    (out/(label+'.S')).write_text('#define JNB_NAV_COUNT 28\n'+function)
(out/'points.S').write_text('#include "'+str(root/'gameplay/jnb_bot_routes.inc')+'"\n')
flags=['-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections']
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc',*flags,'-Wl,--gc-sections',root/'tests/avr_bot_nearest_budget.c',out/'Before.S',out/'After.S',out/'points.S','-o',elf]);run(['avr-objcopy','-O','binary',elf,blob])
symbols={a[2]:int(a[0],16) for line in run(['avr-nm',elf]).splitlines() if len(a:=line.split())==3}
src=cuex_source.select();names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];record=cuex_source.fingerprint(src,names)
stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
with tempfile.TemporaryDirectory(prefix='jnb-nearest-core-') as tmp:
    local=Path(tmp)
    for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
    for name in names:shutil.copyfile(src/name,local/name)
    runner=out/'runner';run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),root/'tests/avr_core_runner.c',*[local/name for name in names],'-o',runner])
    with tempfile.TemporaryDirectory(prefix='jnb-nearest-sd-') as sd:
        data=json.loads(run([runner,blob,*[hex(symbols[name]) for name in ['core_result','core_cases','core_clocks']]],cwd=sd))
cuex_source.unchanged(src,record)
assert data['result']==165 and data['cases']==65536,data
c=data['clocks'];histogram={str(saving):c[13+saving] for saving in range(-1,28)}
assert sum(histogram.values())==65536 and c[0]-c[1]==sum(int(k)*v for k,v in histogram.items())
data.update(passed=True,before={'mean_cycles':c[0]/65536,'minimum_cycles':c[2],'maximum_cycles':c[3]},after={'mean_cycles':c[1]/65536,'minimum_cycles':c[4],'maximum_cycles':c[5]},
    savings={'mean_cycles':(c[0]-c[1])/65536,'minimum_cycles':c[6]-128,'maximum_cycles':c[7]-128,'slower_cases':c[8],'equal_cases':c[9],'faster_cases':c[10],'histogram':histogram},
    scope='All 65536 byte x/y coordinate pairs; actual AVR CPU without interrupts. Both functions use identical absolute CALL and Timer1 wrappers, included in measured cycles. Functional output and ABI are checked separately against the scalar oracle.',
    cuex=record,source_sha256={str(p.relative_to(root)):sha(p) for p in [*sources,root/'gameplay/jnb_bot_routes.inc',root/'tests/avr_bot_nearest_budget.c',Path(__file__)]})
(out/'results.json').write_text(json.dumps(data,indent=2)+'\n');print(json.dumps({k:v for k,v in data.items() if k not in ['cuex','source_sha256','clocks']},indent=2))
