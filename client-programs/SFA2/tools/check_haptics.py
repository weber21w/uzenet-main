"""Exercise the production pulse scheduler with a captured UzeBus transport."""
import subprocess,tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
 p=Path(tmp);(p/'avr').mkdir()
 (p/'uzebox.h').write_text('#include <stdint.h>\ntypedef uint8_t u8;\n')
 (p/'avr/pgmspace.h').write_text('#define PROGMEM\n#define pgm_read_byte(p) (*(const unsigned char *)(p))\n')
 exe=p/'haptics.exe'
 subprocess.run(['gcc','-std=gnu99','-Wall','-Wextra','-Werror','-I'+tmp,str(root/'tools/test_haptics.c'),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
