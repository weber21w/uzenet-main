"""Run the save fault suite through the production AVR storage state machine.

The larger simulated MCU only provides RAM for the fake SD and oracle copies;
the executed save code is the same AVR assembly used on the ATmega644.
"""
from pathlib import Path
import subprocess,re,json,os
root=Path(__file__).resolve().parents[1];out=root/'build/saves'
src=(root/'tests/saves_test.c').read_text()
src=src.replace('static ','').replace('#define PROGMEM','#include <avr/pgmspace.h>')
src=src.replace('#define memcmp_P memcmp','').replace('#define memcpy_P memcpy','')
src=src.replace('s240_lut[1024],disk','s240_lut[1024] __attribute__((aligned(256))),disk')
src=src.replace('#include "../saves.inc"','#define SaveAccess SaveAccessReference\n#include "../../saves.inc"\n#undef SaveAccess\nextern u8 SaveAccess(u8,u8);\nu8 s240_workspace[64];\nvoid SpiWriteSmall1(u16 at,void *p,u8 n){Write1(at,p,n);}')
src=src.replace('static unsigned cases;','unsigned cases;')
src=src.replace('#define CHECK(x) do{++cases;if(!(x)){fprintf(stderr,"line %d: %s\\n",__LINE__,#x);exit(1);}}while(0)',
'''volatile u8 passed;volatile u16 failure;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{++cases;if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)''')
src=src.replace('printf("PASS %u checks\\n",cases);return 0;','passed=1;test_done();for(;;);')
(out/'storage-avr.c').write_text(src)
assembly=(root/'save-players.S').read_text().split('.section .text.SavePlayers,')[0]+'\n#endif\n'
(out/'storage-avr.S').write_text(assembly)
base=str(root)
elf=base+'/build/saves/storage-avr.elf'
subprocess.run(['avr-gcc','-mmcu=atmega1284p','-Os','-g','-mcall-prologues','-ffunction-sections','-fdata-sections','-Wl,--gc-sections','-DGAUNTLET_BL5=1',base+'/build/saves/storage-avr.c',base+'/build/saves/storage-avr.S','-o',elf],check=True)
p=subprocess.run([os.environ.get('AVR_GDB','avr-gdb'),'-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %u\\n", passed, failure, cases'],text=True,capture_output=True,timeout=300)
(out/'storage-avr.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 12103\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,checks=12103,assembly_storage=True,torn_writes=True,corrupt_sectors=True,generation_wrap=True)
(out/'storage-avr.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
