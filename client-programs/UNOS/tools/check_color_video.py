"""Execute the assembled 2bpp scanline and actual C graphics/cursor on host."""
from pathlib import Path
import ctypes as C
import random
import re
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]

def native(tmp,bpp):
    (tmp/'avr').mkdir(exist_ok=True)
    (tmp/'avr/pgmspace.h').write_text('#define PROGMEM\n#define pgm_read_byte(p) (*(const unsigned char*)(p))\n')
    (tmp/'avr/io.h').write_text('')
    (tmp/'uzebox.h').write_text('')
    (tmp/'stub.c').write_text('''#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "uos_spi.h"
#include "uos_display.h"
uint8_t physical[131072]; static unsigned cursor;
uint8_t uzos_palette_lut[256] __attribute__((aligned(256)));
volatile unsigned char uzos_video_prearm_enable;
unsigned guard_calls;
void UosSpiWaitSafe(void){++guard_calls;}
void ProcessFading(void){}
void UosSpiRead(uint8_t b,uint16_t a,void*p,uint16_t n){assert(!b && a+n<=UZEOS_FB_SIZE);memcpy(p,physical+a,n);}
void UosSpiWrite(uint8_t b,uint16_t a,const void*p,uint16_t n){assert(!b && a+n<=UZEOS_FB_SIZE);memcpy(physical+a,p,n);}
void UosSpiSeqWriterInit(UosSpiSeqWriter*w,uint8_t b,uint16_t a){(void)w;assert(!b);cursor=a;}
void UosSpiSeqWriterBytes(UosSpiSeqWriter*w,const uint8_t*p,uint16_t n){(void)w;assert(cursor+n<=UZEOS_FB_SIZE);memcpy(physical+cursor,p,n);cursor+=n;}
void UosSpiSeqWriterEnd(UosSpiSeqWriter*w){(void)w;}
''')
    lib=tmp/f'gfx{bpp}.so'
    subprocess.run(['gcc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',
        f'-DUZEOS_BPP={bpp}','-I'+str(tmp),'-I'+str(ROOT),str(ROOT/'gfx/uos_gfx.c'),
        str(ROOT/'cursor.c'),str(ROOT/'videoModeUzeOS/videoModeUzeOS.c'),str(tmp/'stub.c'),'-o',str(lib)],check=True)
    dll=C.CDLL(str(lib)); ram=(C.c_uint8*131072).in_dll(dll,'physical')
    if bpp==2:
        dll.InitializeVideoMode()
        lut=(C.c_uint8*256).in_dll(dll,'uzos_palette_lut')
        before=bytes(color for color in (0,255,0xad,0x40) for _ in range(64))
        assert bytes(lut)==before
        assert dll.UosVideoSetPalette(2,0x22)==1
        assert bytes(lut)==before[:128]+bytes([0x22])*64+before[192:]
        assert C.c_uint.in_dll(dll,'guard_calls').value==1
        saved=bytes(lut)
        assert dll.UosVideoSetPalette(4,0xff)==0 and bytes(lut)==saved
    width,stride=(248,62) if bpp==2 else (376,47)
    height=160; size=stride*height; mask=(1<<bpp)-1
    rng=random.Random(2026+bpp)
    expected=bytearray([0x5a]*len(ram)); ram[:]=expected
    def put(buf,x,y,color):
        if 0<=x<width and 0<=y<height:
            ppb=8//bpp; shift=(ppb-1-x%ppb)*bpp; addr=y*stride+x//ppb
            buf[addr]=(buf[addr]&~(mask<<shift))|((color&mask)<<shift)
    def get(buf,x,y):
        ppb=8//bpp
        return (buf[y*stride+x//ppb]>>((ppb-1-x%ppb)*bpp))&mask
    class Rect(C.Structure): _fields_=[(n,C.c_int16) for n in ('left','top','right','bottom')]
    for color in range(mask+1):
        dll.UosGfxBegin(); dll.UosGfxClear(color); dll.UosGfxEnd()
        for y in range(height):
            for x in range(width): put(expected,x,y,color)
        assert bytes(ram)==expected
        dll.UosGfxBegin()
        for _ in range(150):
            x=rng.randrange(-20,width+20); y=rng.randrange(-20,height+20); value=rng.randrange(mask+1)
            dll.UosGfxSetPixel(x,y,value); put(expected,x,y,value)
            length=rng.randrange(0,80)
            dll.UosGfxHLine(x,y,length,value)
            for xx in range(x,x+length): put(expected,xx,y,value)
        dll.UosGfxEnd(); assert bytes(ram)==expected
    r=Rect(-3,4,27,18)
    dll.UosGfxBegin(); dll.UosGfxInvertRect(C.byref(r)); dll.UosGfxEnd()
    for y in range(4,18):
        for x in range(27): put(expected,x,y,get(expected,x,y)^mask)
    assert bytes(ram)==expected
    # Real cursor save-under must restore all colors at every byte alignment.
    shape=[0x80,0xc0,0xe0,0xf0,0xf8,0xfc,0xe0,0xb0,0x30,0x18]
    white=[0,0,0x40,0x60,0x70,0x78,0x40,0,0,0]
    for x in list(range(8))+[width-8]:
        for y in (0,height-10):
            snapshot=bytes(rng.randrange(256) for _ in range(size))
            ram[:size]=snapshot; ref=bytearray(snapshot)
            dll.UosCursorInit(x,y); dll.UosCursorShow()
            for row in range(10):
                for col in range(8):
                    if shape[row]&(0x80>>col): put(ref,x+col,y+row,0 if white[row]&(0x80>>col) else 1)
            assert bytes(ram[:size])==ref,(bpp,x,y)
            dll.UosCursorHide(); assert bytes(ram[:size])==snapshot
    assert bytes(ram[size:])==bytes([0x5a])*(len(ram)-size)
    print(f'PASS: actual {bpp}bpp C drawing/clipping/inversion and all cursor alignments; SPI bounds guarded')

def assembled(tmp):
    mode=(ROOT/'videoModeUzeOS/videoModeUzeOS.s').read_text()
    macros=mode[mode.index('.macro UZEOS_COLOR_BYTE_STREAM'):mode.index('/* One-time lock')]
    src=tmp/'scan.S'; elf=tmp/'scan.elf'
    src.write_text('.equ UZEOS_PIXOUT,8\n.equ UZEOS_SPDR,46\n.text\n'+macros+
        '\n.global begin,end\nbegin:\n'+(ROOT/'videoModeUzeOS/color_scanline.inc').read_text()+'\nend: ret\n')
    subprocess.run(['avr-gcc','-mmcu=atmega644','-nostdlib',str(src),'-o',str(elf)],check=True,stdout=subprocess.DEVNULL)
    dis=subprocess.check_output(['avr-objdump','-d','-z',str(elf)],text=True)
    symbols={parts[2]:int(parts[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines()
             if len(parts:=line.split())==3}
    instructions=[]
    for line in dis.splitlines():
        m=re.match(r'\s*([0-9a-f]+):\s+(?:[0-9a-f]{2}\s+)+\s*(\w+)\s*([^;]*)',line)
        if m and symbols['begin']<=int(m[1],16)<symbols['end']:
            instructions.append((m[2],m[3].strip()))
    assert instructions
    # Execute every possible byte as byte zero, with varied following bytes.
    for initial in range(256):
        packed=bytes((initial+i*37)&255 for i in range(62))
        registers=[0]*32; registers[25]=packed[0]; clocks=0; source=1; launch=None
        outputs=[]; spacing=[]
        palette=[0,255,0xad,0x40]
        for op,args in instructions:
            regs=[int(r) for r in re.findall(r'\br(\d+)\b',args)]
            if op=='mov': registers[regs[0]]=registers[regs[1]]; cost=1
            elif op=='add': registers[regs[0]]=(registers[regs[0]]+registers[regs[1]])&255; cost=1
            elif op=='ld':
                assert args.endswith('Y'); registers[regs[0]]=palette[registers[28]>>6]; cost=2
            elif op=='out':
                port=int(re.search(r'0x([0-9a-f]+)',args)[1],16); cost=1
                if port==8: outputs.append((clocks+1,registers[regs[0]]))
                else: assert port==46; launch=clocks+1
            elif op=='in':
                assert source<len(packed)
                registers[regs[0]]=packed[source]; source+=1; cost=1
                if launch is not None: spacing.append(clocks+1-launch)
            elif op=='nop': cost=1
            else: raise AssertionError((op,args))
            clocks+=cost
        expected=[palette[(byte>>shift)&3] for byte in packed for shift in (6,4,2,0)]
        assert [v for t,v in outputs]==expected
        assert all(b[0]-a[0]==6 for a,b in zip(outputs,outputs[1:]))
        assert clocks==1488 and len(outputs)==248 and source==62,(clocks,len(outputs),source)
        assert set(spacing)=={23}
    # Old line contract plus the shorter raster and the recovered 16-clock tail.
    assert 167+16+88+1488+4+3+1+45+1+2+3+2==1820
    assert 'UOS_UART_RX_32\n    UOS_UART_RX_32\n    UOS_UART_TX_24' in mode
    assert 'ldi  YH,hi8(uzos_palette_lut)' in mode
    assert '.balign 256\nuzos_palette_lut:' in mode
    mixer=(ROOT/'scanlineMixer/soundMixerUOSBuffered.s').read_text()
    assert not re.search(r'\b(?:YH|YL|r28|r29)\b',mixer)
    print('PASS: assembled 2bpp: all 256 byte values; 248 pixels x 6 clocks = 1488; SPI gap 23; line 1820')
    print('PASS: preserved two 32-clock RX opportunities plus 24-clock TX porch; Y palette page preserved')

if __name__=='__main__':
    with tempfile.TemporaryDirectory(prefix='unos-color-') as name:
        tmp=Path(name); native(tmp,1); native(tmp,2); assembled(tmp)
