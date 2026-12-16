#!/usr/bin/env python3
"""Run linked AVR instructions in the checkout's Uzem CPU core (SDL2 dev required).
Only generated files are patched; shared emulator/kernel sources are unchanged.
The PAKE simulation takes roughly a minute or two on typical development hosts.
"""
from pathlib import Path
import os
import re
import shlex
import subprocess

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / 'default/build/smoke'
default_uzebox = ROOT.parents[1] if (ROOT.parents[1]/'kernel/uzebox.h').exists() else ROOT.parents[2]/'uzebox-master'
UZEBOX = Path(os.environ.get('UZEBOX_ROOT') or default_uzebox).resolve()
EMU = UZEBOX / 'tools/uzem2'
BUILD.mkdir(parents=True, exist_ok=True)

def run(args, **kw):
    return subprocess.run([str(x) for x in args], check=True, **kw)

def symbol(elf, name):
    text = subprocess.check_output(['avr-nm', str(elf)], text=True)
    return int(re.search(r'^([0-9a-f]+) \w '+re.escape(name)+r'$', text, re.M)[1], 16)

# This checkout's Uzem2 has an unfinished lightgun UI. Supply unused UI stubs
# and avoid its X/Y macro collision when building the CPU-only test runner.
src = (EMU / 'avr8.cpp').read_text(errors='replace')
start = src.index('SDL_Color GetPixelColor(')
end = src.index('\n}', start) + 2
src = src[:start] + re.sub(r'\bY\b', 'py', re.sub(r'\bX\b', 'px', src[start:end])) + src[end:]
stubs = '''
static int gunTargetSurfaceInitialized=0,gunLatchedData=0,gunLight=0,gunSawBlack=0;
static SDL_Surface *gunCursorImage=nullptr,*gunTargetSurface=nullptr;
static SDL_Cursor *gunCursor=nullptr;
static SDL_Rect gunEye;
#define GUN_CURSOR_W 1
#define GUN_CURSOR_H 1
#define LG_TRIGGER_BIT 7
#define LG_SENSE_BIT 6
static unsigned gunCursorPixelData[1]={0};
'''
stubs += """
unsigned char worm_spi_ram[131072];
static unsigned worm_spi_state=0,worm_spi_address=0,worm_spi_command=0,worm_spi_mode=0x40;
"""
src = src.replace('using namespace std;', stubs + '\nusing namespace std;')
src = src.replace('case (ports::PORTA):', 'case (ports::PORTA):\n        if(value&0x10)worm_spi_state=0;')
src = src.replace('(SPCR & 0x40) && SD_ENABLED()', '(SPCR & 0x40)')
src = src.replace('if(SD_ENABLED()) spi_calculateClock();', 'spi_calculateClock();')
# A timing-preserving 23LC1024 device model at PA4, alongside the existing SD.
src = src.replace('void avr8::update_spi(){', '''void avr8::update_spi(){
    if((DDRA&0x10)&&!(PORTA&0x10)){
        unsigned b=spiByte; SPDR=0xff;
        if(!worm_spi_state){worm_spi_command=b;worm_spi_address=0;worm_spi_state=1;}
        else if(worm_spi_command==1)worm_spi_mode=b;
        else if(worm_spi_command==5)SPDR=worm_spi_mode;
        else if(worm_spi_state<=3){worm_spi_address=((worm_spi_address<<8)|b)&131071;worm_spi_state++;}
        else {
            if(worm_spi_command==2)worm_spi_ram[worm_spi_address]=b;
            if(worm_spi_command==3)SPDR=worm_spi_ram[worm_spi_address];
            if((worm_spi_mode&0xc0)==0x40)worm_spi_address=(worm_spi_address+1)&131071;
            if((worm_spi_mode&0xc0)==0x80)worm_spi_address=(worm_spi_address&~31)|((worm_spi_address+1)&31);
        }
        return;
    }
    if(!SD_ENABLED()||(PORTD&0x40)){SPDR=0xff;return;}
''')
(BUILD / 'avr8.cpp').write_text(src)
sdl = shlex.split(subprocess.check_output(['pkg-config', '--cflags', '--libs', 'sdl2'], text=True))
runner = BUILD / 'avr-runner'
run(['g++', '-std=c++11', '-O2', '-DNOGDB', '-DLINUX', '-I'+str(EMU),
     ROOT/'tests/avr_runner.cpp', BUILD/'avr8.cpp', EMU/'SDEmulator.cpp', *sdl, '-o', runner])

# Full production image: real startup entropy collection, kernel init, and menu.
run(['make', '-C', ROOT/'default', 'all'])
elf = ROOT / 'default/WormHole.elf'
rom = BUILD / 'WormHole.bin'
run(['avr-objcopy', '-O', 'binary', '-R', '.eeprom', elf, rom])
syms = subprocess.check_output(['avr-nm', str(elf)], text=True)
buttons = int(re.search(r'^([0-9a-f]+) \w buttons(?:\.[^\n]+)?$', syms, re.M)[1], 16)
sd_dir=BUILD/'sd';sd_dir.mkdir(exist_ok=True);(sd_dir/'TEST.UZE').write_bytes(bytes(512))
run([runner, rom, hex(buttons), BUILD/'menu.sram', sd_dir])
vram = symbol(elf, 'vram') & 0xffff
sram = (BUILD/'menu.sram').read_bytes()
font_source=(ROOT/'assets/font_small.inc').read_text()
charset=re.search(r'font_chars\[\].*?="([^"]+)"',font_source)[1]
rows = [''.join(charset[c] if c<len(charset) else '?' for c in sram[vram-256+y*30:vram-256+(y+1)*30]) for y in range(10)]
assert 'UZEWORMHOLE' in rows[0] and 'SEND FILE' in rows[2] and 'RECEIVE FILE' in rows[4], rows
assert 'X: CONTIGUOUS ON' in rows[6], rows
print('PASS: production AVR ROM booted with contiguous receive ON', flush=True)

cases = {
    'handshake': ['tests/avr_handshake.c', 'uw_ed25519.c', 'uw_spake2.c', 'uw_wormhole_crypto.c',
                  'uw_secretbox.c', 'uw_sha256.c', 'uw_hkdf.c', 'uw_rendezvous.c', 'uw_mailbox_handshake.c'],
    'filexfer': ['tests/uzenet/test_wormhole_filexfer.c', 'uzenet_wormhole_filexfer.c', 'uw_filexfer.c', 'uw_sha256.c'],
}
for name, sources in cases.items():
    test_elf, test_bin = BUILD/(name+'.elf'), BUILD/(name+'.bin')
    run(['avr-gcc', '-mmcu=atmega644', '-Os', '-std=gnu99', '-flto', '-mcall-prologues', '-fno-move-loop-invariants',
         '-DUW_CRYPTO_WORKSPACE', '-fsigned-char', '-ffreestanding', '-fomit-frame-pointer',
         '-ffunction-sections', '-fdata-sections', '-Wl,--gc-sections', '-I'+str(ROOT),
         *(ROOT/x for x in sources), '-o', test_elf])
    run(['avr-objcopy', '-O', 'binary', test_elf, test_bin])
    print('Running AVR '+name+' instructions...', flush=True)
    result = subprocess.check_output([str(runner), str(test_bin), hex(symbol(test_elf, 'avr_test_complete')),
                                      str(BUILD/(name+'.sram'))], text=True)
    print(result, end='', flush=True)
    address = (symbol(test_elf, 'avr_test_result') & 0xffff) - 256
    assert (BUILD/(name+'.sram')).read_bytes()[address] == 1, name+' AVR vector failed'
    if name == 'handshake':
        peak = int(re.search(r'stack=(\d+)', result)[1])
        sizes = subprocess.check_output(['avr-size', '-A', str(elf)], text=True)
        static = sum(int(x.split()[1]) for x in sizes.splitlines()
                     if x.split() and x.split()[0] in ('.data', '.bss', '.noinit'))
        # Additional allowance for the production poll/transfer callers and
        # the kernel ISR, absent from the standalone vector harness.
        assert static + peak + 128 <= 4096, 'insufficient production SRAM margin'
        print(f'PASS: {static} static + {peak} measured PAKE stack + 128 caller/ISR reserve <= 4096', flush=True)
# Full-chip authentication through the actual kernel SPI assembly, including
# WRMR/RDMR, bank crossing, and zero-length read/write guards.
import sys
if Path('/usr/lib/python3/dist-packages/nacl').exists():sys.path.insert(0,'/usr/lib/python3/dist-packages')
from nacl.secret import SecretBox
packet=bytes(SecretBox(bytes(range(32))).encrypt(bytes((i*17)&255 for i in range(131032)),bytes(range(24))))
assert len(packet)==131072
(BUILD/'store.fixture').write_bytes(packet)
run(['avr-gcc','-mmcu=atmega644','-Os','-std=gnu99','-flto','-mcall-prologues','-fno-move-loop-invariants',
     '-fsigned-char','-ffreestanding','-fomit-frame-pointer','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
     '-DUW_EXTERNAL_STORE','-DVIDEO_MODE=5','-DTILE_WIDTH=8','-I'+str(ROOT),'-I'+str(UZEBOX/'kernel'),
     '-DFIXTURE_BANK_BYTE='+str(packet[65536]),ROOT/'tests/avr_store.c',ROOT/'uw_secretbox.c',ROOT/'uw_store_avr.c',
     ROOT/'default/spiram.o','-o',BUILD/'store.elf'])
run(['avr-objcopy','-O','binary',BUILD/'store.elf',BUILD/'store.bin'])
print('Running AVR full-chip SPI/authentication instructions...',flush=True)
result=subprocess.check_output([str(runner),str(BUILD/'store.bin'),hex(symbol(BUILD/'store.elf','avr_test_complete')),
                                str(BUILD/'store.sram'),'-',str(BUILD/'store.fixture')],text=True)
print(result,end='',flush=True)
a=(symbol(BUILD/'store.elf','avr_test_result')&65535)-256
assert (BUILD/'store.sram').read_bytes()[a]==1, 'AVR SPI/authentication failed'
print('PASS: 128 KiB SPI bank crossing, authenticated decryption, tamper rejection and empty I/O guards')
print('PASS: AVR smoke tests completed')
