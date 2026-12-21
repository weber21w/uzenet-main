"""Check actual foreground packet/FIFO code against an independent pulse oracle.

The prototype segment uses only pulse waves. Runs through two stream loops,
including the split SPI allocation, then writes the exact synth preview WAV.
"""
from pathlib import Path
import json,subprocess,tempfile,re,struct,wave,sys
R=Path(__file__).resolve().parents[1];out=R/'build/sid';out.mkdir(exist_ok=True)
if (R/'data/sid-catalog.json').exists():
    subprocess.run([sys.executable,str(R/'tests/check_sid_stream.py')],check=True)
    raise SystemExit(0)
meta=json.loads((out/'compiled.json').read_text());stream=(R/'data/BARB-SID.DAT').read_bytes()
prefix=r'''
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;typedef uint32_t u32;
#define SID_HOST 1
#include "platform/audio.h"
static u8 data[23717];
volatile u8 audio_music_ring[192],audio_music_head,audio_music_tail,audio_music_underruns;
volatile u8 spiram_adpcm_music_accumulator,spiram_adpcm_music_volume,spiram_adpcm_music_active;
static u8 GPIOR0,walk_busy;
void AudioBusWait(u16 n){assert(n&&n<=32);}
void SpiRamReadInto(u8 b,u16 a,u8 *p,u16 n){
 u32 address=((u32)b<<16)|a;
 u32 off=address<65536?address-52650:address-116145+12886;
 assert(off+n<=23717);while(n--)*p++=data[off++];
}
'''
driver=r'''
int main(int argc,char **argv){
 assert(argc==3);FILE *f=fopen(argv[1],"rb");assert(f&&fread(data,1,BARB_SID_BYTES,f)==BARB_SID_BYTES);fclose(f);
 f=fopen(argv[2],"wb");assert(f);SidStart();assert(spiram_adpcm_music_volume==BARB_AUDIO_MUSIC_GAIN);
 for(u32 i=0;i<BARB_SID_SAMPLES*2+100;i++){
  if(!(i&15))SidRefill();
  assert(audio_music_head!=audio_music_tail);u8 b=audio_music_ring[audio_music_tail];
  fputc(((i&1)?b>>4:b&15)<<4,f);
  if(i&1){u8 tail=audio_music_tail+1;if(tail==192)tail=0;audio_music_tail=tail;}
 }
 fclose(f);assert(sidLoops>=2);return 0;
}
'''
with tempfile.TemporaryDirectory(prefix='barb-sid-') as t:
    c=Path(t)/'check.c';exe=Path(t)/'check';raw=Path(t)/'actual.raw'
    c.write_text(prefix+(R/'platform/sid.inc').read_text()+driver)
    subprocess.run(['gcc','-std=gnu99','-O2','-fsanitize=address,undefined','-I'+str(R),str(c),'-o',str(exe)],check=True)
    subprocess.run([str(exe),str(R/'data/BARB-SID.DAT'),str(raw)],check=True)
    actual=raw.read_bytes()
params=bytearray(15);ph=[0]*3;pos=remain=loops=0;expected=bytearray()
while len(expected)<len(actual):
    if not remain:
        if pos==len(stream):pos=0;loops+=1
        remain,mask=struct.unpack_from('<HH',stream,pos);pos+=4
        for i in range(15):
            if mask>>i&1:params[i]=stream[pos];pos+=1
        assert remain
    remain-=1;mix=0
    for i in range(3):
        p=params[i*5:i*5+5];ph[i]=(ph[i]+p[0]+p[1]*256)&65535
        assert p[3]&0xf0 in (0,64),p
        if p[3]&8:ph[i]=0;continue
        if p[3]&64:mix+=p[4] if ph[i]>>8>=p[2] else -p[4]
    expected.append(max(0,min(15,8+(mix//8)))*16)
assert actual==expected,next((i for i,(a,b) in enumerate(zip(actual,expected)) if a!=b),None)
with wave.open(str(out/'sid-synth-preview.wav'),'wb') as w:
    gain=int(re.search(r'#define BARB_AUDIO_MUSIC_GAIN (\d+)',(R/'platform/audio.h').read_text())[1])
    preview=bytes(128+((v*gain)>>8)-(gain>>1) for v in actual[:meta['samples']])
    w.setparams((1,1,15180,0,'NONE','not compressed'));w.writeframes(preview)
(out/'synth-check.json').write_text(json.dumps(dict(passed=True,samples=len(actual),loops=loops,
    oracle='independent pulse/parameter/FIFO model',spi_split=True),indent=2)+'\n')
print(f'SID: {len(actual)} samples, two loops and split SPI boundaries match independent oracle')
