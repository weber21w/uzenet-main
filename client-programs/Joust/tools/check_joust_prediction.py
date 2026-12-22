"""Host prediction motion/oracle and actual UART bookkeeping regressions."""
import argparse
import os
import subprocess
import tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--sanitize',action='store_true')
args=p.parse_args()
with tempfile.TemporaryDirectory(prefix='joust-preview-') as directory:
    d=Path(directory);(d/'avr').mkdir()
    (d/'avr/io.h').write_text('''#include <stdint.h>
extern uint8_t UCSR0B,UCSR0A,UBRR0H,UBRR0L,UCSR0C,PORTD,DDRD,SREG;
#define U2X0 1
#define UCSZ01 2
#define UCSZ00 1
#define RXEN0 4
#define TXEN0 3
#define PD3 3
#define _BV(x) (1u<<(x))
''')
    (d/'avr/interrupt.h').write_text('#define cli() ((void)0)\n')
    (d/'avr/pgmspace.h').write_text('#define PROGMEM\n#define memcpy_P memcpy\n#define PSTR(s) (s)\n')
    (d/'uzebox.h').write_text('#include <stdint.h>\nuint16_t GetVsyncCounter(void);\nvoid WaitVsync(int n);\n')
    (d/'joust_network_compat.h').write_text('#define JOUST_NET_COMPAT_BYTES 49,0,0,0\n')
    flags=[os.environ.get('HOST_CC','cc'),'-std=c99','-O2','-Wall','-Wextra','-Werror',
           '-DJOUST_NATIVE_VIDEO=1','-DMAX_SPRITES=38',f'-I{d}',f'-I{ROOT}',f'-I{ROOT/"include"}']
    if args.sanitize:flags+=['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie']
    sources=[f for f in (ROOT/'src').glob('*.c') if f.name not in ('main.c','game.c')]
    motion=d/'motion'
    subprocess.run([*flags,'-DWITH_UZENET=1',str(ROOT/'tests/joust_prediction_test.c'),
        str(ROOT/'joust_prediction.c'),str(ROOT/'joust_uzebox_input.c'),*map(str,sources),'-o',str(motion)],check=True)
    subprocess.run([str(motion)],check=True)
    firmware=ROOT.parents[1]/'custom-firmware';network=d/'network'
    subprocess.run([*flags,'-DWITH_UZENET=1',f'-I{firmware/"client"}',f'-I{firmware/"include"}',
        str(ROOT/'tests/joust_prediction_net_test.c'),str(firmware/'client/un_minimal.c'),
        str(firmware/'src/un_wire.c'),'-o',str(network)],check=True)
    subprocess.run([str(network)],check=True)
