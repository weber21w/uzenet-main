#!/usr/bin/env python3
from __future__ import annotations
import os, re, struct, subprocess, sys, tempfile, wave
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
AUDIO=ROOT/'audio'/'title.ad4'
HDR=ROOT/'audio'/'title_adpcm4.h'
RAW=ROOT/'audio'/'title.raw'
PREVIEW=ROOT/'audio'/'title_loop_preview.wav'
MK=ROOT/'default'/'Makefile'
LOADER=ROOT/'audio'/'m18_audio_loader.c'
RUNTIME=ROOT/'audio'/'m18_adpcm4_runtime.c'
MODE=ROOT/'rcproam_spivram_mode.c'
APPEND=ROOT/'tools'/'append_m18_audio.py'
BUILD=ROOT/'tools'/'build_m18_adpcm4.py'

STEPS=(1,2,3,4,6,9,13,18,25,35,49,68,88,106,120,127)
IDX=(-1,-1,-1,0,1,2,3,4)

def fail(msg:str):
    print('FAIL:',msg)
    raise SystemExit(1)

def need(cond:bool,msg:str):
    if not cond: fail(msg)

def trans(state:int,code:int):
    step=STEPS[state]; mag=code&7
    d=((2*mag+1)*step+4)//8
    d=max(1,min(127,d))
    if code&8:d=-d
    ns=max(0,min(15,state+IDX[mag]))
    return ns,d

def decode(packed:bytes,n:int):
    acc=128; state=0; out=bytearray()
    for b in packed:
        for code in (b&15,b>>4):
            if len(out)>=n:return bytes(out)
            state,d=trans(state,code);acc=(acc+d)&255;out.append(acc)
    return bytes(out)

def macro_int(text:str,name:str)->int:
    m=re.search(r'^#define\s+'+re.escape(name)+r'\s+([0-9]+)(?:U|UL)?\s*$',text,re.M)
    if not m:fail(f'missing {name}')
    return int(m.group(1))

def validate_image():
    b=AUDIO.read_bytes(); h=HDR.read_text()
    need(len(b)%512==0,'title.ad4 is not sector aligned')
    need(b[:8]==b'M18AD4L1','audio header magic mismatch')
    need(b[-8:]==b'M18AD4!!','audio tail magic mismatch')
    rate,count,flags,payload,samples,file_bytes,source_rate,trim_start,trim_end=struct.unpack_from('<HBBIIIIII',b,8)
    need(rate==15180,'runtime stream must be 15180 Hz / 253 samples per NTSC frame')
    need(source_rate==15720,'unexpected source-rate declaration')
    need(file_bytes==len(b),'file-byte count mismatch')
    need(file_bytes==macro_int(h,'M18_AUDIO_FILE_BYTES'),'generated header file-byte mismatch')
    need(payload==macro_int(h,'M18_AUDIO_PAYLOAD_BYTES'),'generated header payload mismatch')
    need(samples==macro_int(h,'M18_AUDIO_SAMPLE_COUNT'),'generated header sample count mismatch')
    need(count==macro_int(h,'M18_AUDIO_SEG_COUNT') and count>0,'segment count mismatch')
    need(trim_end>trim_start and trim_end<=2_000_000,'invalid trim range')
    pos=40; decoded=[]; prev_end=None
    payload_end=512+payload
    for i in range(count):
        off,q,n,f4,res=struct.unpack_from('<IHI4sH',b,pos);pos+=16
        need(res==0,f'segment {i} reserved bits not zero')
        need(q>0 and q<=65535,f'segment {i} quad count invalid')
        need(n>0 and n%8==0,f'segment {i} sample count not 8-aligned')
        need(off>=512 and off+q*4<=payload_end,f'segment {i} range outside payload')
        need(b[off:off+4]==f4,f'segment {i} first-quad descriptor mismatch')
        d=decode(b[off:off+q*4],n)
        need(len(d)==n,f'segment {i} decode length mismatch')
        if prev_end is not None:
            need(abs(d[0]-prev_end)<=8,f'segment {i} predictor-reset seam too large ({prev_end}->{d[0]})')
        prev_end=d[-1];decoded.append(d)
    pcm=b''.join(decoded)
    need(len(pcm)==samples,'decoded sample total mismatch')
    seam=abs(pcm[-1]-pcm[0])
    need(seam==macro_int(h,'M18_AUDIO_DECODED_LOOP_SEAM_DELTA'),'header loop seam mismatch')
    need(seam<=2,f'loop seam too large ({pcm[-1]}->{pcm[0]})')
    with wave.open(str(PREVIEW),'rb') as w:
        need(w.getnchannels()==1 and w.getsampwidth()==1,'preview WAV format mismatch')
        need(w.getframerate()==15180,'preview WAV sample rate mismatch')
        pv=w.readframes(w.getnframes())
    need(pv==pcm,'preview WAV does not match decoded packed stream')
    return len(b),len(pcm),count,seam

def validate_layout(file_bytes:int):
    mk=MK.read_text(); loader=LOADER.read_text(); runtime=RUNTIME.read_text(); mode=MODE.read_text()
    need('M18_SPI_RAM_BANKS_REQUIRED ?= 64' in mk,'game profile does not default to 64 x 64K = 4 MiB SPI RAM')
    need('M18_AUDIO_SPI_BANK ?= 2' in mk,'audio does not default to SPI bank 2')
    base=2<<16; cap=64<<16
    need(base>=2*65536,'audio base overlaps bank-0 map / reserved low SPI RAM')
    need(base+file_bytes<=cap,'audio image exceeds 4 MiB SPI RAM')
    need('SpiRamInitGetSize()' in loader and 'M18_AUDIO_REQUIRED_BANKS' in loader,'loader does not probe/enforce SPI RAM capacity')
    need('M18_AUDIO_UZE_RECORD_SECTORS 121U' in (ROOT/'audio'/'m18_audio_loader.h').read_text(),'loader does not skip fixed 512+60K UZE record')
    need('M18AD4L1' in loader and 'M18AD4!!' in loader,'loader does not verify audio header/tail')
    need('M18AudioStartLoop' in runtime and 'spiram_adpcm_music_boundary_pending' in runtime,'runtime segmented-loop service missing')
    need('m18_wait_foreground_spi_slot' in mode and 'spiram_adpcm_spi_transaction_open' in mode,'foreground map reads do not coordinate with ADPCM SPI')
    need('m18_read_map_id_run(map_y,x,run,ids);' in mode,'background run no longer batches tile-ID reads')
    need('m18_copy_background_tile' in mode,'background pixels are not sourced from flash tiles')

def validate_packaging(file_bytes:int):
    with tempfile.TemporaryDirectory() as td:
        td=Path(td);base=td/'base.uze';out=td/'RcProAm.uze'
        sample=bytes((i*17+3)&255 for i in range(12345));base.write_bytes(sample)
        subprocess.check_call([sys.executable,str(APPEND),'--uze',str(base),'--audio',str(AUDIO),'--output',str(out)],stdout=subprocess.DEVNULL)
        b=out.read_bytes();record=512+60*1024
        need(len(b)==record+file_bytes,'bundled UZE size mismatch')
        need(b[:len(sample)]==sample,'base UZE bytes changed')
        need(set(b[len(sample):record])<={0},'fixed UZE record padding is not zero')
        need(b[record:record+8]==b'M18AD4L1','audio does not start at sector 121')

def validate_determinism():
    # Full ffmpeg rebuild is optional only if ffmpeg exists. It should be exact.
    if not shutil_which('ffmpeg'): return
    with tempfile.TemporaryDirectory() as td:
        td=Path(td);o=td/'title.ad4';h=td/'title_adpcm4.h';w=td/'preview.wav'
        subprocess.check_call([sys.executable,str(BUILD),'--input',str(RAW),'--source-rate','15720','--output',str(o),'--header',str(h),'--preview',str(w)],stdout=subprocess.DEVNULL)
        need(o.read_bytes()==AUDIO.read_bytes(),'ADPCM asset build is not deterministic')
        need(h.read_bytes()==HDR.read_bytes(),'generated ADPCM header is not deterministic')
        need(w.read_bytes()==PREVIEW.read_bytes(),'decoded preview build is not deterministic')

def shutil_which(name):
    from shutil import which
    return which(name)

def validate_host_c():
    cc=shutil_which('gcc') or shutil_which('clang')
    if not cc:return
    with tempfile.TemporaryDirectory() as td:
        td=Path(td);(td/'avr').mkdir()
        (td/'avr'/'interrupt.h').write_text('#pragma once\nextern unsigned char SREG;\n#define cli() ((void)0)\n')
        (td/'avr'/'io.h').write_text('''#pragma once\n#include <stdint.h>\nextern uint8_t SREG,GPIOR0,GPIOR1,GPIOR2,PORTA,PORTD,DDRA,DDRD,DDRB,SPCR,SPSR;\n#define PA4 4\n#define PD6 6\n#define DDA4 4\n#define DDD6 6\n#define DDB7 7\n#define DDB5 5\n#define SPE 6\n#define MSTR 4\n#define SPI2X 0\n#define SPR0 0\n#define _BV(x) (1u<<(x))\n''')
        (td/'avr'/'pgmspace.h').write_text('''#pragma once\n#include <string.h>\n#define PROGMEM\n#define pgm_read_byte(p) (*(const unsigned char *)(p))\n#define memcpy_P(d,s,n) memcpy((d),(s),(n))\n''')
        (td/'spiram.h').write_text('''#pragma once\n#include <stdint.h>\nuint8_t SpiRamInitGetSize(void);uint8_t SpiRamInit(void);uint8_t SpiRamReadU8(uint8_t,uint16_t);\nvoid SpiRamWriteFrom(uint8_t,uint16_t,void*,uint16_t);\n''')
        (td/'uzebox.h').write_text('#pragma once\nvoid WaitVsync(int);\nextern volatile unsigned char sound_enabled;\n')
        common=[cc,'-std=gnu99','-Wall','-Wextra','-Werror','-fsyntax-only','-DM18_ADPCM4=1','-DM18_RAM_TILES=36','-DM18_DISPLAY_LIST=1','-DM18_SPRITE_VIEW_MASKS=1','-I'+str(td),'-I'+str(ROOT),'-I'+str(ROOT/'audio')]
        subprocess.check_call(common+[str(RUNTIME)])
        subprocess.check_call(common+[str(LOADER)])
        # Compile the mode's ADPCM-aware foreground SPI arbitration path too.
        # __AVR__ makes that branch visible while the local stubs provide the
        # hardware-register names needed for a strict syntax check.
        subprocess.check_call(common+['-D__AVR__=1',str(MODE)])


def main():
    need(AUDIO.exists() and HDR.exists() and RAW.exists() and PREVIEW.exists(),'missing shipped audio assets')
    fb,samples,count,seam=validate_image()
    validate_layout(fb)
    validate_packaging(fb)
    validate_host_c()
    validate_determinism()
    print(f'PASS pass173 audio: {count} ADPCM4 segments, {samples} samples @15180 Hz, {fb} bytes, loop seam {seam}, 4 MiB SPI profile')

if __name__=='__main__':main()
