/* Foreground SPI producers; the scanline consumer owns only ring tails.
 * 192/96/96 bytes give all three streams approximately 25 ms of coverage. */
#include <uzebox.h>
#include <string.h>
#include "audio_assets.h"
#include "commercial_assets.h"


volatile u8 audio_music_ring[192],audio_sfx_ring[2][96];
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
volatile u8 audio_sfx_last=255,audio_sfx_lane,audio_sfx_current[2],audio_sfx_request=255,audio_music_muted;
static u8 audio_commercial;
static u8 music_first,music_end,music_loop,producer_segment;
/* SPI addresses already use24bits; segment lengths are at most65535
 * quads. Retain their complete range without unused fourth bytes. */
typedef struct {SpiAddress position,remaining;} MusicCursor;
MusicCursor music_cursor __asm__("mk_music_cursor") __attribute__((externally_visible));
_Static_assert(sizeof(MusicCursor)==2*sizeof(SpiAddress),"Music cursor wire layout");
#define music_pos (music_cursor.position)
#define music_left (music_cursor.remaining)
static SpiAddress sfx_pos[2];
#ifdef __AVR__
__asm__(".global mk_audio_address_bytes\n.set mk_audio_address_bytes,3");
#endif
static u16 sfx_left[2];
typedef struct __attribute__((packed)){u32 address;u16 quads;} Segment;
typedef struct {u32 address;u16 pairs;} Effect;
void AudioSelectTrack(u8 fighter){
 audio_commercial=0;
 if(fighter>=11){music_first=255;return;}
#ifdef MK_NATIVE_MUSIC_LAYOUT
 /* The exporter verifies these shared segment layouts. Preserve invalid
  * IDs and avoid a flash table/temporary copy for the five used tracks. */
 if(fighter>=3&&fighter<9){music_first=music_end=music_loop=255;return;}
 u8 first=fighter<3?0:(fighter-8)*3;
 music_first=music_loop=first;music_end=first+(fighter==10?2:3);
#else
 u8 track[3];memcpy_P(track,mk_music_tracks[fighter],3);
 music_first=track[0];music_end=track[1];music_loop=track[2];
#endif
}
static u8 NextSegment(u8 n){return n+1<music_end?n+1:music_loop;}
/* Descriptors share the already-loaded audio bank with effect metadata. */
static void MusicSegment(void){
#if !MK_SKIP_INTRO
 if(audio_commercial){
  Segment s;memcpy_P(&s,&mk_commercial_segments[producer_segment],sizeof s);
  music_pos=s.address;music_left=(u32)s.quads*4;return;
 }
#endif
 /* Both cursor words are24bits on AVR, just like the exported descriptor.
    Only the foreground owns them; publish ring bytes after this read ends. */
 AudioRead(MK_MUSIC_SEGMENT_TABLE+(u16)producer_segment*6,&music_cursor,sizeof music_cursor);
}
/* A single byte head store publishes only completed SPI bursts. */
static u8 RingSpace(u8 head,u8 tail,u8 size){return tail>head?tail-head-1:size+tail-head-1;}
void AudioRefill(void){
 /* Batch small producer gaps instead of opening SPI for single bytes.
  * Each ring loop stops with at least 160 music bytes or 88 SFX bytes queued
  * while its stream continues. IRQ consumption during later ring service
  * can reduce that reserve; pause/foreground bus gaps need live checks.
  * Initial empty rings still fill immediately; decoder/IRQ is unchanged. */
 u8 head=audio_music_head,free=RingSpace(head,audio_music_tail,192);
 while(free>=32&&music_left){
  u8 n=192-head;if(n>free)n=free;if(n>music_left)n=music_left;
  AudioRead(music_pos,(void *)(audio_music_ring+head),n);
  head+=n;if(head==192)head=0;audio_music_head=head;
  music_pos+=n;music_left-=n;free=RingSpace(head,audio_music_tail,192);
  if(!music_left){
   producer_segment=NextSegment(producer_segment);
   if(producer_segment==255)audio_music_eof=1;
   else {audio_music_reset_at=head;audio_music_reset_pending=1;MusicSegment();}
  }
 }
 for(u8 i=0;i<2;i++){
  head=audio_sfx_head[i];free=RingSpace(head,audio_sfx_tail[i],96);
  while(free>=8&&sfx_left[i]){
   u8 n=96-head;if(n>free)n=free;if(n>sfx_left[i])n=sfx_left[i];
   AudioRead(sfx_pos[i],(void *)(audio_sfx_ring[i]+head),n);
   head+=n;if(head==96)head=0;audio_sfx_head[i]=head;
   sfx_pos[i]+=n;sfx_left[i]-=n;free=RingSpace(head,audio_sfx_tail[i],96);
   if(!sfx_left[i])audio_sfx_eof[i]=1;
  }
 }
 __asm__ __volatile__(".global mk_audio_refilled\nmk_audio_refilled:" ::: "memory");
}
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
 Effect e;AudioRead(MK_EFFECT_TABLE+(u16)id*sizeof e,&e,sizeof e);
 sfx_pos[i]=e.address;sfx_left[i]=e.pairs*2;audio_sfx_eof[i]=0;
 /* While status is zero the ISR cannot advance this ring. Publish after fill. */
 AudioRefill();spiram_adpcm_sfx_pending_volume[i]=192;
 spiram_adpcm_sfx_active[i]=2;
 audio_sfx_current[i]=audio_sfx_last=id;audio_sfx_lane=i;audio_effects++;return 1;
}

