"""Cold GUI assembly transfer oracles, decimal output and row guards."""
from pathlib import Path
import subprocess,re,json
root=Path(__file__).resolve().parents[1];out=root/'build/level-compression'
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
s=(root/'foreground.S').read_text();a=s.index('.section .text.DivideByTen,');b=s.index('\n',s.index('.size DivideByTen,',a))
(out/'divider.S').write_text(s[a:b]+'\n')
s=(root/'packed-level.inc').read_text();a=s.index('    register u8 dividend asm');b=s.index('    u8 choice=remainder;',a)
fragment=s[a:b].replace('(u8)(game_frame-1)','phase')
(out/'choice.inc').write_text('static u8 PackedChoice(u8 phase,u8 seed,u8 salt,u8 count){\n'+fragment+'    return remainder;\n}\n')
elf=base+'/build/level-compression/helpers.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-DGAUNTLET_TAS_COMPAT=0',
 base+'/tests/loader_helpers_test.c',base+'/tests/loader_spi_mock.S',base+'/loader-helpers.S',
 base+'/build/level-compression/divider.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %lu\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases'],text=True,capture_output=True,timeout=90)
(out/'helpers.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 11008\b',p.stdout),p.stdout+p.stderr
r=dict(passed=True,transfer_cases=768,pause_number_cases=4096,bank_crossings=True,
       wrapped_word_addresses=True,source_and_destination_guards=True,leading_blanks_and_truncation=True,byte_modulo_cases=6144)
(out/'helpers.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
