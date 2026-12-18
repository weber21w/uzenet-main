#!/usr/bin/env python3
from __future__ import annotations
import re, struct, subprocess, sys, tempfile, wave
from pathlib import Path
from shutil import which

ROOT=Path(__file__).resolve().parents[1]
AUDIO=ROOT/'audio'/'title.ad4'
HDR=ROOT/'audio'/'title_adpcm4.h'
RAW=ROOT/'audio'/'title.raw'
SFX_RAW=[ROOT/'assets'/'skid-short.raw',ROOT/'assets'/'skid-long.raw']
PREVIEW=ROOT/'audio'/'title_loop_preview.wav'
SFX_PREVIEW=[ROOT/'audio'/'skid-short_2bit_preview.wav',ROOT/'audio'/'skid-long_2bit_preview.wav']
MK=ROOT/'default'/'Makefile'
LOADER=ROOT/'audio'/'m18_audio_loader.c'
RUNTIME=ROOT/'audio'/'m18_adpcm4_runtime.c'
RUNTIME_H=ROOT/'audio'/'m18_adpcm4_runtime.h'
APP=ROOT/'RcProAm.c'
MODE=ROOT/'rcproam_spivram_mode.c'
APPEND=ROOT/'tools'/'append_m18_audio.py'
BUILD=ROOT/'tools'/'build_m18_adpcm4.py'
sys.path.insert(0,str(ROOT/'tools'))
from adpcm_codec import decode_precedent

STEPS=(1,2,3,4,6,9,13,18,25,35,49,68,88,106,120,127)
IDX=(-1,-1,-1,0,1,2,3,4)

def fail(msg:str):
    print('FAIL:',msg);raise SystemExit(1)
def need(cond:bool,msg:str):
    if not cond:fail(msg)
def trans(state:int,code:int):
    step=STEPS[state];mag=code&7;d=((2*mag+1)*step+4)//8;d=max(1,min(127,d))
    if code&8:d=-d
    return max(0,min(15,state+IDX[mag])),d
def decode4(packed:bytes,n:int):
    acc=128;state=0;out=bytearray()
    for b in packed:
        for code in (b&15,b>>4):
            if len(out)>=n:return bytes(out)
            state,d=trans(state,code);acc=(acc+d)&255;out.append(acc)
    return bytes(out)
def macro_int(text:str,name:str)->int:
    m=re.search(r'^#define\s+'+re.escape(name)+r'\s+([0-9]+)(?:U|UL)?\s*$',text,re.M)
    if not m:fail(f'missing {name}')
    return int(m.group(1))
def wav_pcm(path:Path):
    with wave.open(str(path),'rb') as w:
        need(w.getnchannels()==1 and w.getsampwidth()==1,f'{path.name}: preview must be mono U8')
        need(w.getframerate()==15180,f'{path.name}: preview sample rate mismatch')
        return w.readframes(w.getnframes())

def validate_image():
    b=AUDIO.read_bytes();h=HDR.read_text()
    need(len(b)%512==0,'audio image not sector aligned')
    need(b[:8]==b'M18AD4L2','audio header magic mismatch')
    need(b[-8:]==b'M18AD4!2','audio tail magic mismatch')
    rate,count,flags,payload,samples,file_bytes,source_rate,trim_start,trim_end=struct.unpack_from('<HBBIIIIII',b,8)
    need(rate==15180 and source_rate==15720,'sample-rate metadata mismatch')
    need(file_bytes==len(b)==macro_int(h,'M18_AUDIO_FILE_BYTES'),'file-byte metadata mismatch')
    need(payload==macro_int(h,'M18_AUDIO_PAYLOAD_BYTES'),'payload metadata mismatch')
    need(count==macro_int(h,'M18_AUDIO_SEG_COUNT') and count>0,'music segment count mismatch')
    need(b[36]==2 and b[37]==2 and struct.unpack_from('<H',b,38)[0]==160,'SFX header/table metadata mismatch')
    need(macro_int(h,'M18_AUDIO_SFX_COUNT')==2 and macro_int(h,'M18_AUDIO_SFX_CODEC_BITS')==2,'generated SFX metadata mismatch')

    pos=40;decoded=[];prev_end=None
    music_end=512+macro_int(h,'M18_AUDIO_MUSIC_PAYLOAD_BYTES')
    for i in range(count):
        off,q,n,f4,res=struct.unpack_from('<IHI4sH',b,pos);pos+=16
        need(res==0 and 0<q<=65535,f'music segment {i} metadata invalid')
        need(n>0 and n%8==0,f'music segment {i} sample count invalid')
        need(512<=off and off+q*4<=music_end,f'music segment {i} outside music payload')
        need(b[off:off+4]==f4,f'music segment {i} first quad mismatch')
        d=decode4(b[off:off+q*4],n)
        if prev_end is not None:need(abs(d[0]-prev_end)<=8,f'music segment {i} reset seam too large')
        prev_end=d[-1];decoded.append(d)
    music_pcm=b''.join(decoded)
    need(len(music_pcm)==samples,'music decoded sample total mismatch')
    need(abs(music_pcm[-1]-music_pcm[0])==macro_int(h,'M18_AUDIO_DECODED_LOOP_SEAM_DELTA')<=2,'music loop seam mismatch')
    need(wav_pcm(PREVIEW)==music_pcm,'music preview mismatch')

    sfx_desc=[]
    pos=160
    for i in range(2):
        off,pairs,n,f2,codec,res=struct.unpack_from('<IHI2sB3s',b,pos);pos+=16
        need(codec==2 and res==b'\0\0\0',f'SFX {i} descriptor flags invalid')
        need(pairs==macro_int(h,f'M18_AUDIO_SFX{i}_PAIRS'),f'SFX {i} pair count mismatch')
        need(n==macro_int(h,f'M18_AUDIO_SFX{i}_SAMPLES'),f'SFX {i} sample count mismatch')
        need(off==macro_int(h,f'M18_AUDIO_SFX{i}_OFFSET'),f'SFX {i} offset mismatch')
        packed_bytes=macro_int(h,f'M18_AUDIO_SFX{i}_PACKED_BYTES')
        need(packed_bytes==pairs*2 and n==packed_bytes*4,f'SFX {i} packed/sample relation invalid')
        need(b[off:off+2]==f2,f'SFX {i} first pair mismatch')
        d=decode_precedent(b[off:off+packed_bytes],2,n)
        need(len(d)==n,f'SFX {i} decode length mismatch')
        need(wav_pcm(SFX_PREVIEW[i])==d,f'SFX {i} decoded preview mismatch')
        sfx_desc.append((off,packed_bytes,n,pairs))
    need(sfx_desc[0][0]==music_end,'short SFX does not immediately follow music payload')
    need(sfx_desc[1][0]==sfx_desc[0][0]+sfx_desc[0][1],'long SFX does not immediately follow short SFX')
    need(sfx_desc[1][0]+sfx_desc[1][1]<=512+payload,'SFX payload exceeds declared payload')
    return len(b),len(music_pcm),sfx_desc

def validate_runtime_and_demo(file_bytes:int):
    mk=MK.read_text();loader=LOADER.read_text();runtime=RUNTIME.read_text();rh=RUNTIME_H.read_text();app=APP.read_text();mode=MODE.read_text()
    need('M18_SPI_RAM_BANKS_REQUIRED ?= 64' in mk,'4 MiB SPI RAM requirement lost')
    need('M18_AUDIO_SPI_BANK ?= 2' in mk,'audio SPI base bank changed')
    need('M18_SFX_VOLUME ?= 192' in mk,'SFX mix volume option missing')
    need((2<<16)+file_bytes <= (64<<16),'audio package exceeds 4 MiB SPI RAM')
    need('M18AD4L2' in loader and 'M18AD4!2' in loader,'loader does not verify pass174 package')
    need('M18AudioTriggerSfx' in runtime and 'M18AudioSfxBusy' in runtime,'runtime SFX API missing')
    need('g_sfx_request' in runtime and 'arm_sfx(id)' in runtime,'SFX request is not committed from VSync service')
    need('spiram_adpcm_sfx_refill_pairs=(uint16_t)(s.pairs-1u)' in runtime,'SFX pair cursor not initialized')
    need('spiram_adpcm_sfx_volume=0;' in runtime and 'spiram_adpcm_sfx_pending_volume=(uint8_t)M18_SFX_VOLUME' in runtime,'SFX volume staging missing')
    need('M18_SFX_SKID_SHORT' in rh and 'M18_SFX_SKID_LONG' in rh,'named SFX IDs missing')
    need('demo_sfx_next_delay' in app and '60u+r' in app,'1..4 second demo interval missing')
    need('M18AudioSfxBusy()' in app,'demo does not protect active SFX from truncation')
    need('M18AudioTriggerSfx' in app and 'demo_sfx_rand8()&1u' in app,'demo does not randomly choose both SFX')
    need('M18ProcessSprites(sprites,TEST_CAR_COUNT);' in app and 'demo_sfx_service();' in app,'SFX/scrolling/sprite stress demo integration missing')
    need('m18_wait_foreground_spi_slot' in mode,'shared SPI arbitration path missing')

def validate_packaging(file_bytes:int):
    with tempfile.TemporaryDirectory() as td:
        td=Path(td);base=td/'base.uze';out=td/'RcProAm.uze'
        base.write_bytes(bytes((i*17+3)&255 for i in range(12345)))
        subprocess.check_call([sys.executable,str(APPEND),'--uze',str(base),'--audio',str(AUDIO),'--output',str(out)],stdout=subprocess.DEVNULL)
        b=out.read_bytes();record=512+60*1024
        need(len(b)==record+file_bytes,'bundled UZE size mismatch')
        need(b[record:record+8]==b'M18AD4L2','audio package does not begin at sector 121')

def validate_determinism():
    if not which('ffmpeg'):return
    with tempfile.TemporaryDirectory() as td:
        td=Path(td);o=td/'title.ad4';h=td/'title_adpcm4.h';w=td/'music.wav';s0=td/'s0.wav';s1=td/'s1.wav'
        cmd=[sys.executable,str(BUILD),'--input',str(RAW),'--source-rate','15720','--output',str(o),'--header',str(h),'--preview',str(w),'--sfx-short',str(SFX_RAW[0]),'--sfx-long',str(SFX_RAW[1]),'--sfx-short-preview',str(s0),'--sfx-long-preview',str(s1)]
        subprocess.check_call(cmd,stdout=subprocess.DEVNULL)
        need(o.read_bytes()==AUDIO.read_bytes(),'audio image build not deterministic')
        need(h.read_bytes()==HDR.read_bytes(),'generated audio header not deterministic')
        need(w.read_bytes()==PREVIEW.read_bytes(),'music preview not deterministic')
        need(s0.read_bytes()==SFX_PREVIEW[0].read_bytes() and s1.read_bytes()==SFX_PREVIEW[1].read_bytes(),'SFX previews not deterministic')

def validate_host_c():
    cc=which('gcc') or which('clang')
    if not cc:return
    with tempfile.TemporaryDirectory() as td:
        td=Path(td);(td/'avr').mkdir()
        (td/'avr'/'interrupt.h').write_text('#pragma once\nextern unsigned char SREG;\n#define cli() ((void)0)\n')
        (td/'avr'/'io.h').write_text('''#pragma once\n#include <stdint.h>\nextern uint8_t SREG,GPIOR0,GPIOR1,GPIOR2,PORTA,PORTD,DDRA,DDRD,DDRB,SPCR,SPSR;\n#define PA4 4\n#define PD6 6\n#define DDA4 4\n#define DDD6 6\n#define DDB7 7\n#define DDB5 5\n#define SPE 6\n#define MSTR 4\n#define SPI2X 0\n#define SPR0 0\n#define _BV(x) (1u<<(x))\n''')
        (td/'avr'/'pgmspace.h').write_text('''#pragma once\n#include <string.h>\n#define PROGMEM\n#define pgm_read_byte(p) (*(const unsigned char *)(p))\n#define memcpy_P(d,s,n) memcpy((d),(s),(n))\n''')
        (td/'spiram.h').write_text('''#pragma once\n#include <stdint.h>\nuint8_t SpiRamInitGetSize(void);uint8_t SpiRamInit(void);uint8_t SpiRamReadU8(uint8_t,uint16_t);\nvoid SpiRamWriteFrom(uint8_t,uint16_t,void*,uint16_t);\n''')
        (td/'uzebox.h').write_text('#pragma once\nvoid WaitVsync(int);\nextern volatile unsigned char sound_enabled;\n')
        common=[cc,'-std=gnu99','-Wall','-Wextra','-Werror','-fsyntax-only','-DM18_ADPCM4=1','-DM18_RAM_TILES=36','-DM18_DISPLAY_LIST=1','-DM18_SPRITE_VIEW_MASKS=1','-DM18_SFX_VOLUME=192','-I'+str(td),'-I'+str(ROOT),'-I'+str(ROOT/'audio')]
        subprocess.check_call(common+[str(RUNTIME)])
        subprocess.check_call(common+[str(LOADER)])


def main():
    for p in [AUDIO,HDR,RAW,PREVIEW,*SFX_RAW,*SFX_PREVIEW]:need(p.exists(),f'missing {p.relative_to(ROOT)}')
    fb,music_samples,sfx=validate_image()
    validate_runtime_and_demo(fb);validate_packaging(fb);validate_host_c();validate_determinism()
    print(f'PASS pass174 audio: music {music_samples} samples, SFX pairs {[x[3] for x in sfx]}, package {fb} bytes, random 1..4 s demo, 4 MiB SPI profile')

if __name__=='__main__':main()
