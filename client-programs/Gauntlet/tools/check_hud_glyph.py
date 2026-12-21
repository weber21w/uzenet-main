"""AVR glyph loader, scratch bounds and mono-expansion argument equivalence."""
import ast,json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/hud-glyph';out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
source=(root/'foreground.S').read_text();start=source.index('.section .text.HudGlyph,');end=source.index('.section ',start+1)
(out/'kernel.S').write_text(source[start:end])
c=(root/'Gauntlet.c').read_text();font=re.search(r'error_font\[26\]\[7\] PROGMEM=(\{.*?\});',c,re.S)[1]
rows=ast.literal_eval(font.replace('{','[').replace('}',']'))
rows += [[(i*173+j*31)&255 for j in range(7)] for i in range(26,236)]
# Padding gives byte-address arithmetic a defined fixture for unsupported
# IDs47..255. The production HUD emits only IDs0..46.
font='{'+','.join('{'+','.join(map(str,row))+'}' for row in rows)+'}'
pair=re.search(r'hud_pair\[4\] PROGMEM=(\{.*?\});',c)[1]
(out/'tables.h').write_text('const u8 error_font[236][7] PROGMEM='+font+';\nconst u8 hud_pair[4] PROGMEM='+pair+';\n')
elf=base+'/build/hud-glyph/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g',
 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/hud_glyph_test.c',base+'/build/hud-glyph/kernel.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases'],
 text=True,capture_output=True,timeout=180)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 65536\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=65536,valid_glyph_ids=list(range(47)),all_slot_bytes=True,
 spi_font_letters_percent=True,byte_wrapped_slot_offset=True,full_lut_scratch_guards=True,
 spi_and_mono_call_traces=True,padded_font_fixture_for_unsupported_ids=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
