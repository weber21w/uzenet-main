/* SD loading uses tile pixels/command storage before the title is drawn.
 * Playback is peripheral state, deliberately outside compact gameplay RAM. */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <string.h>
#include <uzebox.h>
#include "joust_audio.h"
#if defined(__AVR__) && JOUST_NATIVE_VIDEO && !defined(JOUST_C_AUDIO_REFERENCE)
#define JOUST_AUDIO_TABLE __attribute__((used,externally_visible))
#endif
#include "joust_audio_pack.h"
#include "joust_synth_pack.h"
#include "joust7800_ram.h"

volatile JoustAudioVoice joust_audio_voices[2];
#if WITH_UZENET
volatile uint8_t joust_audio_enabled;
#else
/* The local profile has spare palette-page storage for this flag. */
extern volatile uint8_t joust_audio_enabled;
#endif
extern uint8_t joust_audio_pending[2];
#define pending joust_audio_pending
#include "joust_sd.h"
extern uint8_t JAB_LoadOnTileStack(void);
extern uint8_t JAB_OpenPack(AudioFat *);
extern uint8_t ram_tiles[];
extern uint8_t palette[];

/* Only tiles 16/17 are used: the SD sector owns bytes 0..511 and the
 * borrowed stack grows from the far end of the tile pool. No new SRAM. */
static void load_bar_begin(void){
 memset(ram_tiles+512,0,32);memset(ram_tiles+544,2,32);
 palette[0]=palette[1]=255;palette[2]=palette[3]=7;
 memset(vram,16,21); /* Include the renderer's one-tile prefetch. */
 extern volatile uint8_t sync_phase;
 while(sync_phase!=0){}
 SetRenderingParameters(FIRST_RENDER_LINE+FRAME_LINES/2,1);
}
void JoustAudio_LoadProgress(uint8_t filled) __attribute__((noinline,used,externally_visible));
void JoustAudio_LoadProgress(uint8_t filled){
 for(uint8_t x=0;x<20;x++)vram[x]=x<filled?17:16;
}

static uint8_t transfer(uint8_t value){
 SPDR=value;while(!(SPSR&_BV(SPIF))){}return SPDR;
}
static void __attribute__((noinline)) begin(uint8_t command,uint8_t sector){
 PORTA&=~_BV(PA4);transfer(command);transfer(sector>>7);transfer(sector<<1);transfer(0);
}
static void end(void){PORTA|=_BV(PA4);}
uint8_t JoustAudio_LoadPack(void) __attribute__((noinline,used,externally_visible));
uint8_t JoustAudio_LoadPack(void){
 AudioFat *fs=(AudioFat *)(void *)sprites;
 memset(fs,0,sizeof(*fs));fs->buffer=ram_tiles;
 if(!JAB_HasLoader())return 1;
 uint8_t error=JAB_Init(fs);
 if(error)return 2;
 /* Sequential mode, not page mode. Never probe/write beyond 128 KiB. */
 PORTA&=~_BV(PA4);transfer(1);transfer(0x40);end();
 PORTA&=~_BV(PA4);transfer(5);uint8_t mode=transfer(0);end();
 if((mode&0xc0)!=0x40)return 3;
 load_bar_begin();
 if(!JAB_OpenPack(fs))return 4;
 const uint8_t last_sector=(JOUST_AUDIO_PACK_BYTES-1)/512;
 uint8_t sector=0;
 do{
  if(JAB_Read(fs))return 5;
  uint16_t count=sector==last_sector?(JOUST_AUDIO_PACK_BYTES-1)%512+1:512;
  begin(2,sector);for(uint16_t i=0;i<count;i++)transfer(ram_tiles[i]);end();
  JoustAudio_LoadProgress((uint16_t)(sector+1)*10/(last_sector+1));
  if(sector!=last_sector && JAB_Next(fs))return 5;
 }while(sector++!=last_sector);
 /* Validate the final copy: covers SD data, SPI transfer and missing/aliased RAM. */
 uint16_t crc=0;begin(3,0);
 sector=0;
 do{
  uint16_t count=sector==last_sector?(JOUST_AUDIO_PACK_BYTES-1)%512+1:512;
  for(uint16_t i=0;i<count;i++)crc=JAB_Crc16(crc,transfer(0));
  JoustAudio_LoadProgress(10+(uint16_t)(sector+1)*10/(last_sector+1));
 }while(sector++!=last_sector);
 end();return crc==JOUST_AUDIO_IMAGE_CRC16?0:7;
}
void JoustAudio_Init(void){
 WaitVsync(1);SetRenderingParameters(FIRST_RENDER_LINE,0);
 PORTA|=_BV(PA4);DDRA|=_BV(PA4);PORTD|=_BV(PD6);DDRD|=_BV(PD6);
 DDRB|=_BV(PB7)|_BV(PB5);SPCR=_BV(SPE)|_BV(MSTR);SPSR=_BV(SPI2X);
 joust_audio_status=JAB_LoadOnTileStack();
 /* Stop the single-line raster before clearing its borrowed tiles/palette. */
 extern volatile uint8_t sync_phase;
 while(sync_phase!=0){}
 SetRenderingParameters(FIRST_RENDER_LINE,0);
 end();PORTD|=_BV(PD6);SPCR=_BV(SPE)|_BV(MSTR);SPSR=_BV(SPI2X);
 GPIOR0=GPIOR1=GPIOR2=0;
 pending[0]=pending[1]=255;
 memset(ram_tiles,0,512);memset(vram,128,VRAM_SIZE);
 /* Mode 13's frame flag is raised by scanout, so WaitVsync cannot be used
  * while render_lines_count is zero. Re-enable at the sync-phase boundary. */
 while(sync_phase!=0){}
 SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);
 memset((void *)joust_audio_voices,0,sizeof joust_audio_voices);
 for(uint8_t i=0;i<2;i++){
  joust_audio_voices[i].position[2]=i?0xa7:0x5d;
  joust_audio_voices[i].left[0]=joust_audio_voices[i].left[1]=255;
 }
 joust_audio_enabled=joust_audio_status==0?1:2;
}
#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO || defined(JOUST_C_AUDIO_REFERENCE)
void JoustAudio_Play(uint8_t channel,uint8_t sound){
 if(channel>1 || !joust_audio_enabled || sound>=21)return;
 if(joust_audio_enabled==2){
  joust_audio_voices[channel].left[0]=255;return;
 } /* Synth follows game-owned SFX cursors; restart even an identical note. */
 pending[channel]=pgm_read_byte(JoustAudioSoundMap+sound);
 joust_audio_voices[channel].mode=4;
}
void JoustAudio_EndSkid(uint8_t channel){
#if JOUST_AUDIO_STATE_VARIANTS
 JoustAudio_Play(channel,20u);
#else
 JoustAudio_Stop(channel);
#endif
}
void JoustAudio_Stop(uint8_t channel){
 if(channel>1)return;
 if(joust_audio_enabled==2){
  joust_audio_voices[channel].predictor=0;
  joust_audio_voices[channel].left[0]=255;return;
 }
 pending[channel]=255;joust_audio_voices[channel].mode=4;
}
void JoustAudio_Service(void){
 if(joust_audio_enabled==2){
  for(uint8_t i=0;i<2;i++){
   volatile JoustAudioVoice *voice=&joust_audio_voices[i];
   uint8_t state=R8(SFXChannel0Index+i),sound=state&127;
   uint8_t cursor=(state&128)?0:R8(SFXPitchCursorBase+i);
   if(sound>=19){voice->predictor=0;voice->left[0]=255;continue;}
   if(voice->left[0]==sound && voice->left[1]==cursor)continue;
   voice->left[0]=sound;voice->left[1]=cursor;
   if(cursor>=pgm_read_byte(JoustSynthLengths+sound)){voice->predictor=0;continue;}
   const uint8_t *recipe=JoustSynthRecipes+pgm_read_word(JoustSynthOffsets+sound)+2u*cursor;
   uint8_t step=pgm_read_byte(recipe),shape=pgm_read_byte(recipe+1);
   voice->position[1]=step;voice->accumulator=shape>>7;
   voice->predictor=shape&63; /* Publish amplitude after phase/shape. */
  }
  return;
 }
 if(joust_audio_enabled!=1)return;
 for(uint8_t i=0;i<2;i++)if(!joust_audio_voices[i].mode && pending[i]<19){
  const uint8_t *clip=JoustAudioClips[pending[i]];
  for(uint8_t n=0;n<3;n++)joust_audio_voices[i].position[n]=pgm_read_byte(clip+n);
  for(uint8_t n=0;n<2;n++)joust_audio_voices[i].left[n]=pgm_read_byte(clip+3+n);
  pending[i]=255;joust_audio_voices[i].mode=2;
 }
}

#endif /* Portable runtime reference; native AVR lives in standalone assembly. */
