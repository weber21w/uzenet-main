/* NES cartridge sequences, rendered by the stock scanline mixer.
 * SD is touched only during startup. SPI transactions and all sequencing run
 * in main(), never in the video/music ISR or the deterministic game state. */
#include <string.h>
#include <avr/pgmspace.h>
#include <util/atomic.h>
#include <petitfatfs/pff.h>
#include <spiram.h>
#include "audio.h"
#include "audio-assets.h"

typedef struct {u16 pos,step;u8 wait,id,control;} Voice;
typedef struct {Voice voice[6];u8 queue[16],count;u16 field;u8 initialized,scratch[12];} AudioState;
extern AudioState nes_audio;
extern const s8 nes_audio_waves[];
typedef char AudioWorkspaceFits[(sizeof(AudioState)<=97)?1:-1];
volatile u8 nes_audio_ready,nes_audio_error;
volatile u16 nes_audio_fields,nes_audio_requests,nes_audio_dropped,nes_audio_missed;
volatile u16 nes_audio_loaded;

/* The stock callback stays constant-time: the inline mixer already has its
 * reserved scanline cycles. SD/SPI and control decoding never run here. */
void ProcessMusic(void){}

u8 NesTableByte(u16 address){return SpiRamReadU8(0,16+address);}

void NesSoundRequest(u8 id){
 if(id>69)return;
 if(!id)nes_audio.count=0;
 if(nes_audio.count==sizeof(nes_audio.queue)){nes_audio_dropped++;return;}
 nes_audio.queue[nes_audio.count++]=id;
}

void NesAudioInit(void){
 FATFS fs;u8 scratch[128];UINT got;
 memset(&nes_audio,0,sizeof(nes_audio));
 nes_audio_error=1;
 if(pf_mount(&fs)!=FR_OK)return;
 nes_audio_error=2;
 if(SpiRamInitGetSize()<2)return;
 /* The cycle-timed SPI RAM assembly doesn't poll SPSR. Clear its completed
  * transfer flag before returning the bus to Petit FatFs' polled driver. */
 (void)SPSR;(void)SPDR;
 nes_audio_error=3;
 if(pf_open("QBERT.UZE")!=FR_OK)return;
 /* Petit FatFs walks the FAT chain, including fragmented FAT16/32 files. */
 for(u16 skip=0;skip<61952;skip+=sizeof(scratch))
  if(pf_read(scratch,sizeof(scratch),&got)!=FR_OK||got!=sizeof(scratch))return;
 u16 checksum=0;
 nes_audio_error=4;
 for(u32 pos=0;pos<NES_AUDIO_BYTES;){
  u8 count=NES_AUDIO_BYTES-pos<sizeof(scratch)?NES_AUDIO_BYTES-pos:sizeof(scratch);
  if(pf_read(scratch,count,&got)!=FR_OK||got!=count)return;
  if(!pos){
   nes_audio_error=7;
   if(memcmp_P(scratch,PSTR("QBAUD01"),7)||scratch[7]||
      ((u16)scratch[8]|((u16)scratch[9]<<8))!=NES_AUDIO_BYTES/4||
      ((u16)scratch[10]|((u16)scratch[11]<<8))!=NES_AUDIO_DIRECTORY||
      ((u16)scratch[12]|((u16)scratch[13]<<8))!=NES_AUDIO_CHECKSUM)return;
   nes_audio_error=4;
  }
  for(u8 i=0;i<count;i++)if(pos+i>=16)checksum+=scratch[i];
  SpiRamWriteFrom(pos>>16,(u16)pos,scratch,count);
  (void)SPSR;(void)SPDR;
  pos+=count;nes_audio_loaded=pos;
 }
 nes_audio_error=5;
 if(checksum!=NES_AUDIO_CHECKSUM)return;
 /* This kernel's older pf_mount(NULL) reinitializes the card and dereferences
  * NULL; it is not an unmount API. No filesystem calls occur after this point,
  * so its startup-only FATFS pointer is never used again. */
 mixer.channels.type.noise.barrel=1;
 nes_audio_error=0;nes_audio_ready=1;
 NesSoundRequest(53); /* Original menu music. */
}

static void Request(u8 id){
 nes_audio_requests++;
 if(!id){memset(nes_audio.voice,0,sizeof(nes_audio.voice));return;}
 SpiRamReadInto(0,NES_AUDIO_DIRECTORY+(u16)id*12,nes_audio.scratch,12);
 for(u8 i=0;i<6;i++){
  u16 pos=nes_audio.scratch[i*2]|((u16)nes_audio.scratch[i*2+1]<<8);
  Voice *v=&nes_audio.voice[i];
  if(pos&&id>=v->id){
   v->pos=pos;v->wait=0;v->id=id;
   if(!i){nes_audio.voice[4].id=0;nes_audio.voice[4].pos=0;}
  }
 }
}

void NesAudioService(u16 field){
 if(!nes_audio_ready)return;
 if(nes_audio.initialized){
  u16 elapsed=field-nes_audio.field;if(!elapsed)return;
  if(elapsed>1)nes_audio_missed+=elapsed-1;
 }
 nes_audio.initialized=1;nes_audio.field=field;nes_audio_fields++;
 for(u8 i=0;i<nes_audio.count;i++)Request(nes_audio.queue[i]);
 nes_audio.count=0;
 for(u8 i=0;i<6;i++){
  Voice *v=&nes_audio.voice[i];
  if(!v->id)continue;
  if(v->wait&&--v->wait)continue;
  for(u8 jump=0;jump<2;jump++){
   if(v->pos>=NES_AUDIO_BYTES/4){nes_audio_error=6;v->id=0;break;}
   SpiRamReadInto(v->pos>>14,v->pos<<2,nes_audio.scratch,4);
   u8 hold=nes_audio.scratch[0];
   if(!hold){v->id=0;break;}
   if(hold==255){v->pos=nes_audio.scratch[1]|((u16)nes_audio.scratch[2]<<8);continue;}
   v->wait=hold;v->step=nes_audio.scratch[1]|((u16)nes_audio.scratch[2]<<8);
   v->control=nes_audio.scratch[3];v->pos++;break;
  }
 }
 /* Slots 4/5 overlay pulse 1/noise, exactly as in the NES driver. The
  * underlying sequences continue to advance while another voice masks them. */
 for(u8 ch=0;ch<4;ch++){
  u8 lane=ch;if(ch==0&&nes_audio.voice[4].id)lane=4;
  if(ch==3&&nes_audio.voice[5].id)lane=5;
  Voice *v=&nes_audio.voice[lane];u8 gain=v->id?(v->control&15):0;
  if(ch<3){
   u8 wave=ch==2?4:(v->control>>4)&3;
   /* Publish the two-byte step/pointer atomically against the scanline ISR.
    * This is a short register copy, never an SPI transaction. */
   ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
    struct MixerWaveChannelStruct *m=&mixer.channels.type.wave[ch];
    u8 phase=(uintptr_t)m->position;
    if(v->control&128){phase=0;m->positionFrac=0;}
    m->position=(const char *)nes_audio_waves+(u16)wave*256+phase;
    m->step=v->step;m->volume=gain*(ch==2?7:6);
   }
  }else{
   mixer.channels.type.noise.params=v->step;
   mixer.channels.type.noise.volume=gain*2;
  }
 }
}

/* One presentation clock is shared by main() and ESP startup. Keeping it in
 * AudioState lets reset waits advance the original score without moving the
 * deterministic game or doing any SPI work in the video interrupt. */
void NesAudioFrame(void){NesAudioService(nes_audio.field+1);}
void NesAudioWaitVsync(u8 fields){
 while(fields--){WaitVsync(1);NesAudioFrame();}
}
