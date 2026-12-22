"""Check packed preview loading and reproduce the prior encoded-offset bug."""
import argparse,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--out',type=Path,required=True);p.add_argument('--runner',type=Path,required=True);p.add_argument('--baseline',action='store_true');a=p.parse_args();out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
base=ROOT/'default/native/iteration275-build145';source=base/'source' if a.baseline else ROOT
if a.baseline:(out/'joust_asm_offsets.h').write_bytes((base/'active-asm-offsets.h').read_bytes())
kernel=out if a.baseline else ROOT/'default/native/kernel'
flags=['-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-DJOUST_NATIVE_VIDEO=1','-DJOUST_PACKED_BIRD_FLAGS=1','-DJOUST_TRIM_TITLE_RAM=1','-DWITH_UZENET=0',*['-I'+str(p) for p in [source,source/'include',source/'tools',kernel]]]
ref=out/'ram_reference.c';ref.write_text((source/'src/ram.c').read_text().replace('u8 ram[JOUST7800_RAM_SIZE];',''))
elf=out/'load.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc',*flags,str(ROOT/'tests/native_preview_load146_avr.c'),str(ref),str(source/'tools/native_prediction_avr.S'),str(source/'tools/native_packed_code_avr.S'),str(source/'tools/native_packed_ram_writer_avr.S'),str(base/'active-ram-translator.S' if a.baseline else ROOT/'default/native/kernel/joust_ram_translate.S'),'-Wl,--gc-sections','-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
sym={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=l.split())==3}
run=subprocess.run([str(a.runner.resolve()),str(hx),str(sym['load_result']),'critical',str(dump)],capture_output=True,text=True)
data=dump.read_bytes();at=lambda name:sym[name]&4095
result=dict(baseline=a.baseline,result=data[at('load_result')],error=data[at('load_error')],difference=data[at('load_difference')],cases=int.from_bytes(data[at('load_cases'):at('load_cases')+2],'little'))
if a.baseline:assert result['result']==90 and result['error']==1 and result['difference'] in (7,8,13,18),result
else:assert run.returncode==0 and result['result']==165 and result['error']==0 and result['cases']==10240,result
(out/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result))
