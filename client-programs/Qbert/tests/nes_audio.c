#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <uzebox.h>
struct MixerWaveChannelStruct {u8 volume;u16 step;u8 positionFrac;const char *position;};
struct MixerNoiseChannelStruct {u8 volume,params;u16 barrel;u8 divider,reserved;};
struct MixerStruct {struct {struct {struct MixerWaveChannelStruct wave[3];struct MixerNoiseChannelStruct noise;}type;}channels;}mixer;
u8 SPSR,SPDR;
#include "../mode74/game/audio.c"
AudioState nes_audio;
const s8 nes_audio_waves[1280] __attribute__((aligned(256)))={0};
static u8 cache[131072];
static FILE *cartridge;
static u16 waited_fields;
void WaitVsync(u8 fields){assert(fields==1);waited_fields+=fields;}
int pf_mount(FATFS *fs){(void)fs;return 0;}
int pf_open(const char *name){assert(!strcmp(name,"QBERT.UZE"));rewind(cartridge);return 0;}
int pf_read(void *dst,UINT length,UINT *got){*got=fread(dst,1,length,cartridge);return 0;}
u8 SpiRamInitGetSize(void){return 2;}
u8 SpiRamReadU8(u8 bank,u16 at){assert((u32)bank*65536+at<sizeof(cache));return cache[(u32)bank*65536+at];}
void SpiRamReadInto(u8 bank,u16 at,void *dst,u16 length){u32 pos=(u32)bank*65536+at;assert(pos+length<=NES_AUDIO_BYTES);memcpy(dst,cache+pos,length);}
void SpiRamWriteFrom(u8 bank,u16 at,void *src,u16 length){u32 pos=(u32)bank*65536+at;assert(pos+length<=sizeof(cache));memcpy(cache+pos,src,length);}
static u16 Word(FILE *f){u8 lo=fgetc(f),hi=fgetc(f);return lo|((u16)hi<<8);}
int main(int argc,char **argv){
 assert(argc==3);cartridge=fopen(argv[1],"rb");assert(cartridge);NesAudioInit();
 assert(nes_audio_ready&&!nes_audio_error&&nes_audio_loaded==NES_AUDIO_BYTES);fclose(cartridge);
 FILE *fixture=fopen(argv[2],"rb");assert(fixture);u16 field=65530;u32 compared=0;
 for(u8 request=1;request<=69;request++){
  assert(fgetc(fixture)==request);u16 frames=Word(fixture);
  NesSoundRequest(0);NesSoundRequest(request);
  for(u16 f=0;f<frames;f++){
   NesAudioService(field++);
   for(u8 lane=0;lane<6;lane++){
    u8 active=fgetc(fixture);u16 step=Word(fixture);u8 control=fgetc(fixture);
    Voice *v=&nes_audio.voice[lane];
    if(!!v->id!=active||(active&&(v->step!=step||v->control!=control))){
     fprintf(stderr,"request %u frame %u lane %u: got %u/%u/%u expected %u/%u/%u\n",request,f,lane,!!v->id,v->step,v->control,active,step,control);abort();
    }
    compared++;
   }
  }
 }
 assert(fgetc(fixture)==EOF);fclose(fixture);
 assert(!nes_audio_error&&!nes_audio_dropped&&!nes_audio_missed);
 /* Original priority: menu melody continues under an auxiliary pulse effect. */
 NesSoundRequest(0);NesSoundRequest(53);NesAudioService(field++);
 u16 melody=nes_audio.voice[0].pos;
 NesSoundRequest(7);NesAudioService(field++);
 assert(nes_audio.voice[0].id==53&&nes_audio.voice[4].id==7);
 for(u8 i=0;i<30;i++)NesAudioService(field++);
 assert(!nes_audio.voice[4].id&&nes_audio.voice[0].id==53&&nes_audio.voice[0].pos!=melody);
 NesSoundRequest(0);NesAudioService(field++);
 for(u8 i=0;i<3;i++)assert(!mixer.channels.type.wave[i].volume);
 assert(!mixer.channels.type.noise.volume);
 /* ESP reset waits must sequence every field and rejoin main's same clock,
  * including a 16-bit wrap, without advancing gameplay or losing a note. */
 nes_audio.field=65530;nes_audio_fields=0;
 NesSoundRequest(53);NesAudioWaitVsync(2);NesAudioWaitVsync(150);NesAudioWaitVsync(12);
 assert(waited_fields==164&&nes_audio_fields==164&&nes_audio.field==158);
 NesAudioFrame();assert(nes_audio_fields==165&&nes_audio.field==159);
 assert(!nes_audio_missed&&!nes_audio_error&&!nes_audio_dropped);
 printf("PASS: %lu lane/field comparisons against original NES driver; 69 requests, loops, priorities, stop and field wrap\n",(unsigned long)compared);
}
