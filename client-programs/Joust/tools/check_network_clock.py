"""Reproduce the former immediate timeout, then verify the actual fix."""
import os,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix='joust-clock-') as d:
 p=Path(d);(p/'avr').mkdir()
 (p/'avr/io.h').write_text('''#include <stdint.h>
extern uint8_t UCSR0B,UCSR0A,UBRR0H,UBRR0L,UCSR0C,PORTD,DDRD,SREG;
#define U2X0 1
#define UCSZ01 2
#define UCSZ00 1
#define RXEN0 4
#define TXEN0 3
#define PD3 3
#define _BV(x) (1u<<(x))
''')
 (p/'avr/interrupt.h').write_text('#define cli() ((void)0)\n')
 (p/'avr/pgmspace.h').write_text('#define PROGMEM\n#define memcpy_P memcpy\n#define PSTR(s) (s)\n')
 (p/'uzebox.h').write_text('#include <stdint.h>\nuint16_t GetVsyncCounter(void);\nvoid WaitVsync(int n);\n')
 (p/'joust_network_compat.h').write_text('#define JOUST_NET_COMPAT_BYTES 1,2,3,4\n')
 flags=[os.environ.get('HOST_CC','cc'),'-std=c99','-O2','-Wall','-Wextra','-Werror','-ffunction-sections','-fdata-sections','-DMAX_SPRITES=38','-DJOUST_NATIVE_VIDEO=1','-DWITH_UZENET=1',
        *['-I'+str(x) for x in (p,ROOT,ROOT/'include',ROOT/'firmware-client/client',ROOT/'firmware-client/include')]]
 fixed=p/'fixed';subprocess.run([*flags,str(ROOT/'tests/joust_net_clock_test.c'),'-Wl,--gc-sections','-o',str(fixed)],check=True)
 subprocess.run([str(fixed)],check=True)
 source=(ROOT/'joust_net.c').read_text();needle=' time=now();\n if(joust_network_phase'
 assert source.count(needle)==1
 old=p/'old-net.c';old.write_text(source.replace(needle,' if(joust_network_phase'))
 before=p/'before';subprocess.run([*flags,'-DJOUST_NET_SOURCE="'+str(old)+'"',str(ROOT/'tests/joust_net_clock_test.c'),'-Wl,--gc-sections','-o',str(before)],check=True)
 result=subprocess.run([str(before)],capture_output=True,text=True)
 assert result.returncode!=0 and 'JNET_INFO' in result.stderr,result
 print('Pre-fix code reproduces immediate timeout; fixed code passes all three clock boundaries')
