/* Foreground SPI producers; the scanline consumer owns only ring tails.
 * 192/96/96 bytes give all three streams approximately 25 ms of coverage. */
#include <uzebox.h>
#include <string.h>
#include "audio_assets.h"
#include "archive_assets.h"
#include "bus.h"
#if SAMSHO4_BUILD
#define SFX_RING_BYTES 102
#else
#define SFX_RING_BYTES 96
#endif
volatile u8 audio_music_ring[192],audio_sfx_ring[2][SFX_RING_BYTES];
volatile u8 audio_music_head,audio_music_tail,audio_sfx_head[2],audio_sfx_tail[2];
volatile u8 audio_music_underruns,audio_sfx_underruns[2];
volatile u8 audio_music_eof,audio_sfx_eof[2],audio_music_reset_at,audio_music_reset_pending;
volatile u8 spiram_adpcm_music_active,spiram_adpcm_music_volume,spiram_adpcm_music_loop;
volatile u8 spiram_adpcm_music_accumulator=128,spiram_adpcm_music_adpcm_state;
volatile u8 spiram_adpcm_music_boundary_pending;
/* SFX status: 0 inactive, 1 decoding, 2 published start awaiting byte boundary. */
volatile u8 spiram_adpcm_sfx_active[2],spiram_adpcm_sfx_volume[2],spiram_adpcm_sfx_pending_volume[2];
volatile u8 spiram_adpcm_sfx_accumulator[2]={128,128},spiram_adpcm_sfx_adpcm_state[2],audio_sfx_packed1;
volatile u16 audio_boundaries,audio_effects;
volatile u8 audio_sfx_last=255,audio_sfx_lane,audio_sfx_current[2],audio_sfx_request=255;
/* With SS4_ASM_AUDIO the refill loop is ss4_asm.S's, sharing this state. */
#if defined(SS4_ASM_AUDIO) && SS4_ASM_AUDIO
#define AUDIO_LINK
#else
#define AUDIO_LINK static
#endif
static u8 music_first;
AUDIO_LINK u8 music_end,music_loop,producer_segment;
AUDIO_LINK u32 music_pos,music_left,sfx_pos[2];
AUDIO_LINK u16 sfx_left[2];
typedef struct {u32 address;u16 quads;} Segment;
typedef struct {u32 address;u16 pairs;u8 first0,first1;} Effect;
static Segment ReadSegment(u8 n){Segment s;AudioRead(AUDIO_DIRECTORY_SLOT+(u16)n*6,&s,6);return s;}
void AudioSelectTrack(u8 fighter){
 if(fighter==255){music_first=255;return;}
 u8 track[3];AudioRead(AUDIO_DIRECTORY_SLOT+AUDIO_SEGMENT_COUNT*6+(u16)fighter*3,track,3);
 music_first=track[0];music_end=track[1];music_loop=track[2];
}
AUDIO_LINK void MusicSegment(void){Segment s=ReadSegment(producer_segment);music_pos=s.address;music_left=(u32)s.quads*4;}
#if defined(SS4_ASM_AUDIO) && SS4_ASM_AUDIO
void AudioRefill(void); /* ss4_asm.S */
/* ss4_asm.S assumes these ring sizes. */
typedef char AudioRingSizes[SFX_RING_BYTES==102&&sizeof audio_music_ring==192?1:-1];
#else
static u8 NextSegment(u8 n){return n+1<music_end?n+1:music_loop;}
/* A single byte head store publishes only completed SPI bursts. */
static u8 RingSpace(u8 head,u8 tail,u8 size){return tail>head?tail-head-1:size+tail-head-1;}
void AudioRefill(void){
 u8 head=audio_music_head,free=RingSpace(head,audio_music_tail,192);
 while(free&&music_left){
  u8 n=192-head;if(n>free)n=free;if(n>music_left)n=music_left;
  AudioRead(music_pos,(void *)(audio_music_ring+head),n);
  head+=n;if(head==192)head=0;audio_music_head=head;
  music_pos+=n;music_left-=n;free-=n;
  if(!music_left){
   producer_segment=NextSegment(producer_segment);
   if(producer_segment==255)audio_music_eof=1;
   else {audio_music_reset_at=head;audio_music_reset_pending=1;MusicSegment();}
  }
 }
 for(u8 i=0;i<2;i++){
  head=audio_sfx_head[i];free=RingSpace(head,audio_sfx_tail[i],SFX_RING_BYTES);
  while(free&&sfx_left[i]){
   u8 n=SFX_RING_BYTES-head;if(n>free)n=free;if(n>sfx_left[i])n=sfx_left[i];
   AudioRead(sfx_pos[i],(void *)(audio_sfx_ring[i]+head),n);
   head+=n;if(head==SFX_RING_BYTES)head=0;audio_sfx_head[i]=head;
   sfx_pos[i]+=n;sfx_left[i]-=n;free-=n;
   if(!sfx_left[i])audio_sfx_eof[i]=1;
  }
 }
}
#endif
static void AudioCancel(u8 i){
 spiram_adpcm_sfx_active[i]=0;spiram_adpcm_sfx_volume[i]=0;
 audio_sfx_head[i]=audio_sfx_tail[i];sfx_left[i]=0;
}
static void AudioStreamsStop(void){
 spiram_adpcm_music_active=0;spiram_adpcm_music_volume=0;music_left=0;
 AudioCancel(0);AudioCancel(1);OCR2A=128;
 audio_sfx_request=255;spiram_adpcm_music_boundary_pending=0;
}
void AudioStart(void){
 if(music_first==255)return;
 producer_segment=music_first;audio_music_head=audio_music_tail=0;
 spiram_adpcm_music_adpcm_state=0;spiram_adpcm_music_accumulator=128;
 GPIOR0=0;GPIOR1=0;GPIOR2=0;audio_sfx_packed1=0;
 audio_music_eof=0;MusicSegment();AudioRefill();
 audio_music_reset_at=0;audio_music_reset_pending=1;
 spiram_adpcm_music_boundary_pending=0;
 spiram_adpcm_music_loop=music_loop!=255;
 spiram_adpcm_music_volume=192;spiram_adpcm_music_active=1;
}
void MbAdpcmVsyncService(void){if(spiram_adpcm_music_boundary_pending){spiram_adpcm_music_boundary_pending=0;audio_boundaries++;}}
static u8 AudioEffectOn(u8 i,u8 id){
 if(id>=AUDIO_SFX_COUNT||spiram_adpcm_sfx_active[i])return 0;
 Effect e;AudioRead(AUDIO_DESCRIPTOR_OFFSET+(u16)id*8,&e,8);
 sfx_pos[i]=e.address;sfx_left[i]=e.pairs*2;audio_sfx_eof[i]=0;
 /* While status is zero the ISR cannot advance this ring. Publish after fill. */
 AudioRefill();spiram_adpcm_sfx_pending_volume[i]=192;
 spiram_adpcm_sfx_active[i]=2;
 audio_sfx_current[i]=audio_sfx_last=id;audio_sfx_lane=i;audio_effects++;return 1;
}
u8 AudioEffect(u8 id){return AudioEffectOn(0,id);}
