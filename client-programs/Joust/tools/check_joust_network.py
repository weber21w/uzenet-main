"""Host regressions for the native front end and actual UART v4 client."""
import os,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
FW=Path(os.environ.get('UZENET_FIRMWARE',ROOT.parents[2]/'uzenet-master/custom-firmware'))
with tempfile.TemporaryDirectory(prefix='joust-net-') as d:
 p=Path(d);(p/'avr').mkdir()
 (p/'avr/io.h').write_text('''#include <stdint.h>
extern uint8_t UCSR0B,UCSR0A,UBRR0H,UBRR0L,UCSR0C,PORTD,DDRD,SREG;
#define U2X0 1
#define UCSZ01 2
#define UCSZ00 1
#define RXEN0 4
#define TXEN0 3
#define PD1 1
#define PD3 3
#define _BV(x) (1u<<(x))
''')
 (p/'avr/interrupt.h').write_text('#define cli() ((void)0)\n')
 (p/'avr/pgmspace.h').write_text('#define PROGMEM\n#define memcpy_P memcpy\n#define PSTR(s) (s)\n')
 (p/'uzebox.h').write_text('#include <stdint.h>\nuint16_t GetVsyncCounter(void);\nvoid WaitVsync(int n);\n')
 (p/'joust_network_compat.h').write_text('#define JOUST_NET_COMPAT_BYTES 1,2,3,4\n')
 common=[os.environ.get('HOST_CC','cc'),'-std=c99','-O2','-Wall','-Wextra','-Werror','-DMAX_SPRITES=38',f'-I{p}',f'-I{ROOT}',f'-I{ROOT/"include"}']
 if os.environ.get('JOUST_SANITIZE'):common+=['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie']
 subprocess.run([*common,'-DJOUST_NATIVE_VIDEO=1','-DWITH_UZENET=1',f'-I{FW/"client"}',f'-I{FW/"include"}',str(ROOT/'tests/joust_net_test.c'),str(FW/'client/un_minimal.c'),str(FW/'src/un_wire.c'),'-o',str(p/'net')],check=True)
 subprocess.run([str(p/'net')],check=True)
 sources=[x for x in (ROOT/'src').glob('*.c') if x.name not in ('main.c','frontend.c')]
 subprocess.run([*common,'-DWITH_UZENET=0',str(ROOT/'tests/joust_frontend_test.c'),str(ROOT/'joust_frontend.c'),*map(str,sources),'-o',str(p/'ui')],check=True)
 subprocess.run([str(p/'ui')],check=True)
 (p/'frontend_kernel.h').write_text('struct SpriteStruct { unsigned char x,y,tileIndex,flags; };\n')
 subprocess.run([*common,'-include',str(p/'frontend_kernel.h'),'-DJOUST_NATIVE_VIDEO=1','-DWITH_UZENET=1',str(ROOT/'tests/joust_online_frontend_test.c'),str(ROOT/'joust_frontend.c'),*map(str,sources),'-o',str(p/'online-ui')],check=True)
 subprocess.run([str(p/'online-ui')],check=True)
