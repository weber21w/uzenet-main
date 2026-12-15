"""Execute UI protocol, menu, glyph and paging models against native AVR assembly."""
from pathlib import Path
import hashlib,json,shutil,subprocess,sys,tempfile
root=Path(__file__).resolve().parents[1];sys.path.insert(0,str(root/'tools'));import cuex_source
out=root/'tests/build/features72-ui-unit';out.mkdir(parents=True,exist_ok=True);(out/'results.json').write_text('{"passed":false}\n')
def run(a,**kw):return subprocess.check_output([str(v) for v in a],text=True,**kw)
text=(root/'gameplay/jnb_text.S').read_text();start=text.index('.section .text.JnbTextGlyph');(out/'glyph.S').write_text(text[start:])
(out/'call.S').write_text('.text\n'+''.join('.global Ui'+name+'Call\nUi'+name+'Call:\n call '+fn+'\n sts ui_result,r24\n ret\n' for name,fn in [('Op','JnbChatOp'),('Glyph','JnbTextGlyph'),('Footer','JnbUiFooter')]))
elf=out/'test.elf';blob=out/'test.bin'
run(['avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-DJNB_UI_TEST=1',root/'tests/avr_ui_test.c',root/'tests/avr_core_abi.S',root/'gameplay/jnb_ui.S',out/'glyph.S',out/'call.S','-o',elf]);run(['avr-objcopy','-O','binary',elf,blob])
symbols={a[2]:int(a[0],16) for line in run(['avr-nm',elf]).splitlines() if len(a:=line.split())==3}
src=cuex_source.select();names=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c','cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c'];record=cuex_source.fingerprint(src,names)
stub=out/'stub/SDL2';stub.mkdir(parents=True,exist_ok=True);(stub/'SDL.h').write_text('/* CPU only */\n')
with tempfile.TemporaryDirectory(prefix='jnb-ui-core-') as tmp:
    local=Path(tmp)
    for p in src.glob('*.h'):shutil.copyfile(p,local/p.name)
    for name in names:shutil.copyfile(src/name,local/name)
    runner=out/'runner';run(['cc','-O2','-w','-I'+str(stub.parent),'-I'+str(local),root/'tests/avr_core_runner.c',*[local/name for name in names],'-o',runner])
    with tempfile.TemporaryDirectory(prefix='jnb-ui-sd-') as sd:
        report=json.loads(run([runner,blob,*[hex(symbols[n]) for n in ['core_result','core_cases','core_clocks']]],cwd=sd))
cuex_source.unchanged(src,record);assert report['result']==165,report
report.update(passed=True,cuex=record,source_sha256={name:hashlib.sha256((root/name).read_bytes()).hexdigest() for name in ['gameplay/jnb_ui.S','gameplay/jnb_text.S','tests/avr_ui_test.c','tests/run_avr_ui.py']})
(out/'results.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS',report['cases'],'AVR menu/chat/glyph/footer/ABI cases')
