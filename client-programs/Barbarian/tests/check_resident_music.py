"""Compare the actual resident FIFO producer with the preceding full catalog.

The old archive is a test oracle only. Runtime packaging contains the compact
score, and all mocked runtime transfers use SPI RAM. This test also makes
recursive refill attempts from every score transfer and checks the busy guard.
"""
from pathlib import Path
import json,subprocess,hashlib,tempfile
R=Path(__file__).resolve().parents[1]
meta=json.loads((R/'data/sid-catalog.json').read_text());out=R/'build/resident-player-check';out.mkdir(parents=True,exist_ok=True)
prefix=r'''
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;typedef int16_t s16;typedef int8_t s8;typedef uint32_t u32;
'''
reference=prefix+r'''
u16 sidPhase[3];u8 sidHalf,sidLow,sidParameters[15];
#include "tests/reference/sid_render.inc"
static unsigned read16(FILE *f){unsigned a=fgetc(f),b=fgetc(f);assert(a<=255&&b<=255);return a|(b<<8);}
int main(int argc,char **argv){assert(argc==4);FILE *in=fopen(argv[1],"rb"),*out=fopen(argv[3],"wb");assert(in&&out);assert(!fseek(in,atol(argv[2]),SEEK_SET));uint8_t buffer[16];
 for(;;){unsigned n=read16(in),mask=read16(in);if(!n)break;for(unsigned i=0;i<15;i++)if(mask&(1<<i)){int v=fgetc(in);assert(v>=0);sidParameters[i]=v;}
 while(n){u8 take=n>32?32:n,bytes=(take+sidHalf)>>1;SidRender(buffer,take);assert(fwrite(buffer,1,bytes,out)==bytes);n-=take;}}
 /* A complete score excerpt may end with one pending low nibble. */fclose(in);fclose(out);}
'''
producer=prefix+r'''
#include "platform/audio.h"
#include "data/platform-layout.h"
void SpiRamReadInto(u8,u16,void *,u16);
void SpiRamWriteFrom(u8,u16,const void *,u16);
u8 barbAsmLineBuf[107];
u8 audio_music_ring[BARB_MUSIC_FIFO_BYTES],audio_music_head,audio_music_tail,audio_music_eof;
u8 spiram_adpcm_music_active,spiram_adpcm_music_volume,spiram_adpcm_music_accumulator,GPIOR0;
#include "platform/sid.inc"
#include "tests/reference/sid_render.inc"
volatile uint8_t walk_busy;static uint8_t archive[5074];static unsigned recursive_calls,prepared;static u8 ahead[128];
void AudioBusWait(uint16_t n){assert(!walk_busy);assert(n>0&&n<=32);assert(sidBusy);uint8_t head=audio_music_head;AudioRefillMusic();SidPrepare();assert(audio_music_head==head);assert(sidBusy);recursive_calls++;}
void SpiRamReadInto(uint8_t bank,uint16_t offset,void *dest,uint16_t n){assert(walk_busy);if(!bank){assert(offset>=BARB_MUSIC_AHEAD_BASE&&offset-BARB_MUSIC_AHEAD_BASE+n<=128);memcpy(dest,ahead+offset-BARB_MUSIC_AHEAD_BASE,n);walk_busy=0;return;}assert(bank==1);assert(offset>=57104&&offset-57104+n<=sizeof archive);memcpy(dest,archive+offset-57104,n);walk_busy=0;}
void SpiRamWriteFrom(u8 bank,u16 offset,const void *src,u16 n){assert(walk_busy&&sidBusy);assert(!bank&&offset>=BARB_MUSIC_AHEAD_BASE&&offset-BARB_MUSIC_AHEAD_BASE+n<=128);memcpy(ahead+offset-BARB_MUSIC_AHEAD_BASE,src,n);walk_busy=0;prepared+=n;}
int main(int argc,char **argv){assert(argc==6);FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(archive,1,sizeof archive,f)==sizeof archive);assert(fgetc(f)==EOF);fclose(f);
 unsigned song=atoi(argv[2]),count=atoi(argv[3]),done=0;assert(song>=1&&song<=3);SidSelect(song);f=fopen(argv[4],"wb");assert(f);uint32_t rng=123456;
 if(atoi(argv[5])){AudioRefillMusic();for(unsigned i=0;i<100;i++)SidPrepare();SidSelect(song%3+1);for(unsigned i=0;i<8;i++)SidPrepare();SidSelect(song);}
 while(done<count){
 if(atoi(argv[5])){unsigned budget=(rng>>8)%20;while(budget--)SidPrepare();}
 u8 scratch[107];memcpy(scratch,barbAsmLineBuf,107);AudioRefillMusic();assert(!memcmp(scratch,barbAsmLineBuf,107));assert(!walk_busy);assert(!sidBusy);assert(spiram_adpcm_music_active);u8 ready=audio_music_head>=audio_music_tail?audio_music_head-audio_music_tail:BARB_MUSIC_FIFO_BYTES+audio_music_head-audio_music_tail;assert(ready);
 rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;unsigned n=1+rng%180;if(n>ready)n=ready;if(n>count-done)n=count-done;
 while(n--){fputc(audio_music_ring[audio_music_tail],f);if(++audio_music_tail==BARB_MUSIC_FIFO_BYTES)audio_music_tail=0;done++;}}
 fclose(f);assert(recursive_calls);if(atoi(argv[5]))assert(prepared);fprintf(stderr,"FIFO: song=%u bytes=%u recursive_refill_attempts=%u\n",song,done,recursive_calls);}
'''
def run(*args,**kw):return subprocess.run(list(map(str,args)),cwd=R,check=True,**kw)
reports=[]
with tempfile.TemporaryDirectory(prefix='barb-resident-music-') as temp:
 T=Path(temp);(T/'reference.c').write_text(reference);(T/'producer.c').write_text(producer)
 run('gcc','-O2','-Wall','-Werror','-I'+str(R),T/'reference.c','-o',T/'reference')
 run('gcc','-O2','-Wall','-Werror','-DSCORE_IO_HOST','-I'+str(R),T/'producer.c',R/'platform/resident_score.c',R/'platform/resident_score_io.c',R/'platform/resident_envelope.c','-o',T/'producer')
 for row in meta['tracks']:
  song=row['song'];count=row['samples']//2
  run(T/'reference',R/'data/BARB-SID.DAT',row['begin'],T/'expected.bin')
  expected=(T/'expected.bin').read_bytes()
  for idle in (0,1):
   run(T/'producer',R/'data/BARB-SCORE.DAT',song,count,T/'actual.bin',idle)
   actual=(T/'actual.bin').read_bytes();assert len(actual)==count and actual==expected,(song,idle)
  item=dict(song=song,pcm_bytes=count,sha256=hashlib.sha256(actual).hexdigest(),exact=True,recursive_refill_checked=True,staged_and_starved_modes_exact=True,scratch_preserved_during_refill=True,song_switch_flush_checked=True);reports.append(item);print(item,flush=True)
(out/'results.json').write_text(json.dumps(reports,indent=2)+'\n')
