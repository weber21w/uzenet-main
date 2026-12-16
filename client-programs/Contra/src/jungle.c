/* Native Jungle gameplay slice and optional renderer benchmark.
 * GPL-3.0-or-later. Art and music are extracted from the user's ROM at build.
 */
#include <uzebox.h>
#include <spiram.h>
#include <avr/interrupt.h>
#include <util/atomic.h>
#include <string.h>
#include <petitfatfs/pff.h>
#include "audio/2a03.h"
#include "assets.h"
#include "sprites.h"
#include "gameplay.h"
#include "background.h"
#include "background_constants.inc"
#include "pcm.h"
#include "levels.h"
#include "net/network.h"
#ifndef CONTRA_RELEASE
#define CONTRA_RELEASE 0
#endif

extern volatile u8 sync_phase,sync_pulse;
extern u8 jungle_palette[16];
extern void JungleBlit(u8*,const u8*,u8);

volatile u8 video_ready,video_busy,video_misses;
volatile u8 video_bank,video_high,video_xbyte;
volatile u8 video_row_base,video_row_limit;
volatile u16 jungle_fields,jungle_presented;
volatile u8 jungle_error,audio_underruns,sample_request;
volatile u16 pcm_tail;
volatile u16 pcm_head_address;
volatile u8 pcm_underruns;
u8 pcm_ring[512] __attribute__((aligned(256)));
static u16 pcm_head;
static u16 pcm_source;
static u16 pcm_remaining;
static u8 audio_queue[16][16];
static volatile u8 audio_head,audio_tail;
static u16 audio_frame;
static volatile u8 audio_due;
static u8 effect_timer,effect_kind;
static FATFS filesystem;
u8 work[256];

#define MAX_ACTORS 16
#define BULLETS 16
#define MAX_OBJECTS (MAX_ACTORS+BULLETS)
static u16 object_offsets[MAX_ACTORS];
static u8 object_stride[MAX_ACTORS];
volatile u8 jungle_bullet_count;
#if CONTRA_RELEASE
#define jungle_benchmark 0
#else
volatile u8 jungle_benchmark;
#endif
typedef struct {u8 x,y,w,h,id;} Object;
typedef struct {u8 x,y,w,h;} History;
static Object objects[MAX_OBJECTS];
static u8 draw_actor_count,draw_view_byte,draw_opaque_count;
static u8 bullet_head[112],bullet_next[BULLETS];
static u8 bullet_rows[BULLETS],bullet_row_count;
static History history[2][MAX_OBJECTS];
static u8 previous_opaque[2][MAX_ACTORS];
static u8 previous_opaque_count[2];
static u8 previous_count[2];
static u8 dirty_left[224],dirty_right[224];
static u8 dirty_top,dirty_bottom;
volatile u8 jungle_actor_count,jungle_object_count;
volatile u8 jungle_auto;
volatile u16 jungle_camera;
volatile u16 jungle_compose_fields,jungle_max_compose_fields;
volatile u16 jungle_logic_ticks,jungle_late_draws;
volatile u16 jungle_last_restore_bytes,jungle_last_restore_runs;
volatile u8 jungle_draw_period;
static u16 old_pad;
static u8 back_buffer;
static u16 player_x;
static s16 player_lift,player_velocity;
static u8 auto_move_right,auto_jump_ticks;
#if CONTRA_RELEASE
#define tour_active 0
#define tour_request 0
#else
volatile u8 tour_active,tour_request;
static u8 tour_combo_latch;
static void tour_tick(u16 pad);
static void tour_load(void);
static void tour_draw(void);
#endif
static volatile u8 runtime_ready;
volatile u8 runtime_mode; /* 0 menu, 1 local, 2 network, 3 joining */
static u8 menu_choice,menu_changed=1,result_screen;
volatile u8 jungle_loading,jungle_transition;
u8 window_columns[24];
extern u8 background_cache[168];
volatile u8 jungle_stream_column,jungle_stream_slot,jungle_stream_row,jungle_stream_jobs;
volatile u8 jungle_stream_unsafe,jungle_stream_resets;
volatile u16 jungle_stream_rows;
static u16 last_window_camera,front_camera_world;

/* Do not start a transfer near the video ISR's exclusive SPI interval.
 * The guard covers the byte burst, command setup, and a normal sync ISR. */
static void bus_wait(u16 n){
    /* 18 clocks/byte plus command/ABI overhead. Use whole-line headroom for
     * this transfer, instead of reserving eight lines for every short burst. */
    u8 margin=n<=64?1:(n<=152?2:(n<=232?3:4));
    while(video_ready && sync_phase && sync_pulse>=8 && sync_pulse<=232+margin){}
}
static void read_spi(u32 a,void *p,u16 n){
    bus_wait(n);video_busy=1;SpiRamReadInto(a>>16,(u16)a,p,n);video_busy=0;
}
static void write_stage_row(u8 bank,u16 address,u16 n){
    bus_wait(n);video_busy=1;SpiRamWriteFrom(bank,address,work,n);video_busy=0;
}

static void benchmark_tick(u16 pad){
    jungle_logic_ticks++;
    if((pad&BTN_START)&&!(old_pad&BTN_START))jungle_auto^=1;
    if((pad&BTN_SELECT)&&!(old_pad&BTN_SELECT)){
        jungle_actor_count+=4;if(jungle_actor_count>16)jungle_actor_count=4;
    }
    if(jungle_auto){
        u16 camera=jungle_camera;
        if(!(jungle_logic_ticks&1)){
            if(camera<1536)camera++;

        }
        jungle_camera=camera;player_x=camera+34;
        if(!--auto_jump_ticks){
            auto_jump_ticks=150;if(!player_lift)player_velocity=28;
        }
    }else{
        if((pad&BTN_RIGHT)&&player_x<1650)player_x++;
        if((pad&BTN_LEFT)&&player_x)player_x--;
        if((pad&BTN_A)&&!(old_pad&BTN_A)&&!player_lift)player_velocity=28;
        jungle_camera=player_x>60?(player_x-60)&~1U:0;
        if(jungle_camera>1536)jungle_camera=1536;
    }
    old_pad=pad;
    player_lift+=player_velocity;player_velocity-=2;
    if(player_lift<0){player_lift=0;player_velocity=0;}
    if(player_lift>256)player_lift=256;
}

/* The source tone mixer is unchanged. Only the optional fifth PCM voice and
 * its fixed-cycle hook are added to the local copy of Zelda3's inline mixer. */
static void audio_tick(void){
    jungle_fields++;
    network_poll_due=1;
    if(!runtime_ready)return;
    audio_due=1;
    /* Bounded gameplay runs once per field, independent of draw progress.
     * Reentrant kernel sync/audio interrupts remain enabled during this call.
     * All terrain reads are flash; the simulation never accesses SPI or SD. */
    u16 pad=ReadJoypad(0);u8 stepped=0;
#if !CONTRA_RELEASE
    u8 combo=(pad&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT);
    if(combo&&!tour_combo_latch){
        if(tour_active)tour_request=9;
        else{tour_active=1;tour_request=1;}
    }
    tour_combo_latch=combo;
    if(tour_active){jungle_logic_ticks++;tour_tick(pad);return;}
#endif
    if(jungle_benchmark)benchmark_tick(pad);
    else{
        jungle_logic_ticks++;
        if(!jungle_loading){
            if(runtime_mode==1){JungleGameTickPair(GamePad(0),GamePad(1));stepped=1;}
            else if(runtime_mode==2)stepped=NetworkTick();
        }
        jungle_camera=jungle_game.camera/2;
    }
    asm volatile(".global JungleLogicDone\nJungleLogicDone:" ::: "memory");
    u8 tail=audio_tail;
    if(tail==audio_head){if(!jungle_loading)audio_underruns++;return;}
    u8 *r=audio_queue[tail];
    ApuPulse1StepLo=r[0];ApuPulse1StepHi=r[1];ApuPulse1Amp=r[2];ApuPulse1DutyLimit=r[3];
    ApuPulse2StepLo=r[4];ApuPulse2StepHi=r[5];ApuPulse2Amp=r[6];ApuPulse2DutyLimit=r[7];
    ApuTriStepLo=r[8];ApuTriStepHi=r[9];ApuTriAmp=r[10];
    ApuNoiseAmp=r[11];ApuNoiseReload8=r[12];ApuNoiseMode=r[13];
    if(r[14]&1)ApuPulse1PhaseLo=ApuPulse1PhaseHi=0;
    if(r[14]&2)ApuPulse2PhaseLo=ApuPulse2PhaseHi=0;
    if(r[14]&4)ApuTriPhaseLo=ApuTriPhaseHi=0;
    if(r[15])sample_request=r[15];
    audio_tail=(tail+1)&15;
    /* Small live effects share the unchanged fixed-cycle NES mixer. Music
     * resumes its normal channel values after each short envelope. */
    if(stepped && jungle_game.events){
        effect_kind=jungle_game.events;
        effect_timer=(effect_kind&28)?12:3;
    }
    if(effect_timer){
        effect_timer--;
        if(effect_kind&8){ApuPulse2StepHi=8;ApuPulse2StepLo=0;ApuPulse2Amp=10;ApuPulse2DutyLimit=64;}
        else{ApuNoiseAmp=(effect_kind&20)?14:7;ApuNoiseReload8=(effect_kind&20)?31:3;ApuNoiseMode=0;}
    }
}

static void __attribute__((noinline)) refill_audio(void){
    /* An interrupt during the refill sets this again for the next field. */
    audio_due=0;
    u8 next=(audio_head+1)&15;
    if(!tour_active){
    while(next!=audio_tail){
        read_spi(AUDIO_ADDRESS+(u32)audio_frame*16,audio_queue[audio_head],16);
        audio_frame++;if(audio_frame==AUDIO_FRAMES)audio_frame=0;
        audio_head=next;
        next=(audio_head+1)&15;
    }
    }
    u8 request;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){request=sample_request;sample_request=0;}
    u16 tail;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){tail=pcm_tail-(u16)pcm_ring;}
    if(request){
        pcm_source=(u16)pcm_samples+pgm_read_word(pcm_offsets+request-1);
        pcm_remaining=pgm_read_word(&sample_assets[request-1].bytes);
        /* Retain already queued samples: the 512-byte lead covers the whole
         * active picture while foreground SPI access is suspended. */
    }
    u16 free=(tail-pcm_head-1)&511;
    while(free){
        u8 count=free>64?64:free;
        if(512-pcm_head<count)count=512-pcm_head;
        u8 take=pcm_remaining<count?pcm_remaining:count;
        if(take){
            memcpy_P(pcm_ring+pcm_head,(const void*)pcm_source,take);
            pcm_source+=take;pcm_remaining-=take;
        }
        memset(pcm_ring+pcm_head+take,0,count-take);
        pcm_head=(pcm_head+count)&511;
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE){pcm_head_address=(u16)pcm_ring+pcm_head;}
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE){tail=pcm_tail-(u16)pcm_ring;}
        free=(tail-pcm_head-1)&511;
    }
}

/* Keep the common no-work check outside the refill function's AVR register
 * saves and stack frame. Dirty rows normally need only this small check. */
static inline __attribute__((always_inline)) void service_audio(void){
    if(audio_due)refill_audio();
    NetworkPoll();
}
void NetworkIdle(void){if(audio_due)refill_audio();}

static u8 load_assets(void){
    if(!runtime_ready){
        if(pf_mount(&filesystem)!=FR_OK)return 1;
        if(!SpiRamInit())return 2;
        strcpy_P((char*)work,PSTR("CONTRA.UZE"));
        if(pf_open((char*)work)!=FR_OK)return 3;
    }
    if(filesystem.fsize!=61952UL+PACKAGE_ASSET_BYTES)return 4;
    if(pf_lseek(61952UL)!=FR_OK)return 5;
    for(u32 a=0;a<ASSET_BYTES;){
        u16 n=ASSET_BYTES-a>256?256:ASSET_BYTES-a,got;
        if(pf_read(work,n,&got)!=FR_OK||got!=n)return 6;
        SpiRamWriteFrom(a>>16,(u16)a,work,n);a+=n;
        if(runtime_ready)service_audio();
    }
    SpiRamReadInto(0,0x7000,jungle_palette,16);
    return 0;
}

#if !CONTRA_RELEASE
#include "tour.inc"
#endif

/* Resolve a physical ring byte to the full-level tile in flash. A column
 * under construction has a per-row commit point shared by both drawing buffers. */
extern void background_restore(u8 y,u8 x,u16 count);

/* New columns are at least one complete NES screen ahead of the camera.
 * Balanced row budgets bound the SPI writes and outrun normal scrolling. */
static void stream_update(u16 camera){
    u8 column=jungle_stream_column;
    if(column>=JUNGLE_TILE_COLUMNS)return;
    if(!jungle_stream_row){
        if(column>=(camera>>5)+23)return;
        u16 old_end=(u16)(window_columns[jungle_stream_slot]+1)*32;
        if(old_end>front_camera_world){jungle_stream_unsafe++;return;}
    }
    /* Guard columns require twice the SPI writes. Balance their per-draw
     * work against ordinary columns while preserving average throughput. */
    u8 rows=jungle_stream_slot<8?5:10;
    for(u8 budget=0;budget<rows;budget++){
        u8 y=jungle_stream_row;
        u8 id=pgm_read_byte(background_map+(u16)(y>>4)*JUNGLE_TILE_COLUMNS+column);
        memcpy_P(work,background_pixels+(u16)id*128+(y&15)*8,8);
        u8 x=jungle_stream_slot*8;
        for(u8 copy=0;copy<2;copy++){
            u8 bank=0,high=copy?0x80:0;
            write_stage_row(bank,((u16)(high+y)<<8)|x,8);
            if(x<64)write_stage_row(bank,((u16)(high+y)<<8)|(x+192),8);
        }
        jungle_stream_rows++;
        jungle_stream_row=y+1;
        if(!(jungle_stream_row&15))background_cache[(u8)(y>>4)*24+jungle_stream_slot]=id;
        service_audio();
        if(jungle_stream_row==112){
            window_columns[jungle_stream_slot]=column;
            jungle_stream_row=0;jungle_stream_column=column+1;
            if(++jungle_stream_slot==24)jungle_stream_slot=0;
            jungle_stream_jobs++;
            break;
        }
    }
}

/* Restart/debug camera jumps are explicit black transitions, never SD seeks.
 * Field dispatch and audio continue; game state waits while the cache is rebuilt. */
static void prepare_window(u16 camera){
    if(camera>=last_window_camera && camera-last_window_camera<=32){last_window_camera=camera;return;}
    jungle_loading=1;video_ready=0;jungle_transition=1;
    u8 base=((camera>>5)/24)*24;
    for(u8 i=0;i<24;i++){
        u8 column=base+i;window_columns[i]=column;
        for(u8 row=0;row<7;row++)background_cache[row*24+i]=column<104?
            pgm_read_byte(background_map+(u16)row*104+column):BACKGROUND_BLANK_TILE;
    }
    jungle_stream_column=base+24;jungle_stream_slot=0;jungle_stream_row=0;
    for(u8 y=0;y<112;y++){
        background_restore(y,0,256);
        write_stage_row(0,(u16)y<<8,256);
        write_stage_row(0,(u16)(y+0x80)<<8,256);
        service_audio();
    }
    previous_count[0]=previous_count[1]=0;
    previous_opaque_count[0]=previous_opaque_count[1]=0;
    while(sync_phase && sync_pulse>7)service_audio();
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
        video_xbyte=(camera/4)%192;video_row_base=video_high;video_row_limit=video_high+112;video_ready=1;jungle_loading=0;
    }
    front_camera_world=camera;last_window_camera=camera;jungle_stream_resets++;
}

static void mark_span(u8 x,u8 y,u8 edge,u8 h,u8 half){
    u8 bottom=y+h;if(bottom>112)bottom=112;
    u8 *left=dirty_left+half+y,*right=dirty_right+half+y;
    while(y++<bottom){
        u8 old_left=*left,old_right=*right;
        *left++=x<old_left?x:old_left;
        *right++=edge>old_right?edge:old_right;
    }
}
static void mark(u8 x,u8 y,u8 w,u8 h){
    if(y<dirty_top)dirty_top=y;
    u8 bottom=y+h;if(bottom>112)bottom=112;
    if(bottom>dirty_bottom)dirty_bottom=bottom;
    u8 edge=x+w-1;
    u8 middle=draw_view_byte+40;
    if(x<middle && edge>=middle){mark_span(x,y,middle-1,h,0);mark_span(middle,y,edge,h,112);}
    else mark_span(x,y,edge,h,x<middle?0:112);
}

static u16 make_benchmark_objects(void){
    draw_opaque_count=0;
    u16 tick,camera,x,pad; s16 lift;u8 autoplay,actors;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
        tick=jungle_logic_ticks;camera=jungle_camera;x=player_x;lift=player_lift;
        pad=old_pad;autoplay=jungle_auto;actors=jungle_actor_count;
    }
    camera&=~1U;
    u8 viewport=(camera/2)%192;draw_view_byte=viewport;
    u8 player_pose=lift?6:((tick/6)%3)*2;
    u8 height=pgm_read_byte(sprite_height+player_pose);
    u8 top=48-height-(lift>>4);
    objects[0]=(Object){viewport+(x-camera)/2,top,pgm_read_byte(sprite_width+player_pose),height,player_pose};
    u8 n=1;
    for(u8 i=1;i<actors;i++){
        u8 id=8+((tick/7+i)&1)*2+(i&1);
        u16 x=camera+((i*23+tick/3)%112);
        u8 height=pgm_read_byte(sprite_height+id);
        u8 y=(i%3==0?89:48)-height;
        objects[n++]=(Object){viewport+(x-camera)/2,y,pgm_read_byte(sprite_width+id),height,id};
    }
    draw_actor_count=n;
    for(u8 i=0;i<n;i++){
        object_offsets[i]=pgm_read_word(sprite_offsets+objects[i].id);
        object_stride[i]=pgm_read_byte(sprite_width+objects[i].id);
    }
    for(u8 i=0;i<BULLETS && i<jungle_bullet_count && (autoplay||(pad&BTN_B));i++){
        u16 x=camera+((tick*2+i*9)%124);
        u8 y=34+(i&3)*14;
        objects[n++]=(Object){viewport+(x-camera)/2,y,1,1,255};
    }
    jungle_object_count=n;
    return camera;
}

/* ROM metasprite origins are retained, rather than aligning every pose by its
 * cropped lower edge. Rendering alone quantizes NES positions to half size. */
static void add_actor(u16 x,s16 y,u8 code,u8 flip){
    if(jungle_object_count>=MAX_ACTORS)return;
    u8 id=pgm_read_byte(sprite_code_to_id+code)+flip;
    s16 left=(s16)(x/2)+(s8)pgm_read_byte(sprite_left+id);
    s16 top=(y-16)/2+(s8)pgm_read_byte(sprite_top+id);
    u8 h=pgm_read_byte(sprite_height+id),stride=pgm_read_byte(sprite_width+id),w=stride,skip=0;
    if(top<0){skip=-top;if(skip>=h)return;h-=skip;top=0;}
    if(top>=112)return;
    u16 camera=(jungle_game.camera/4)*4;
    s16 relative=(left/2)-(s16)(camera/4);
    u8 skip_x=0;
    if(relative<0){skip_x=-relative;if(skip_x>=w)return;w-=skip_x;relative=0;}
    if(relative>=64)return;
    if(relative+w>64)w=64-relative;
    if(top+h>112)h=112-top;
    u8 n=jungle_object_count++;
    objects[n]=(Object){((camera/4)%192)+relative,top,w,h,id};
    object_offsets[n]=pgm_read_word(sprite_offsets+id)+(u16)skip*stride+skip_x;
    object_stride[n]=stride;
}
static u16 make_objects(void){
    if(jungle_benchmark)return make_benchmark_objects();
    /* Retry object preparation if a logic interrupt changed its source.
     * Renderer objects form the snapshot; a second whole Game is unnecessary. */
    u16 before,after,draw_camera;
    do{
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE){before=jungle_logic_ticks;}
        asm volatile("" ::: "memory");
    draw_camera=jungle_game.camera;
    jungle_object_count=0;draw_view_byte=(draw_camera/4)%192;
    for(u8 b=0;b<2;b++){
        u8 age=jungle_game.bridge_age[b];
        if(age<32)continue;
        u8 count=1+(age-32)/32;
        for(u8 cell=0;cell<count;cell++)add_actor((b?1056:768)+16+cell*32,128,128+25,0);
    }
    if(jungle_game.boss_phase){
        add_actor(3216,128,128+40,0);add_actor(3248,128,128+43,0);
        for(u8 cell=0;cell<8 && cell<jungle_game.boss_phase;cell++)
            add_actor(3216+(cell/2)*32,160+(cell&1)*32,128+30+cell/2+(cell&1)*4,0);
    }
    /* Nametable enemies are opaque background patches. Mobile sprites must
     * be composited afterwards, as on the original NES picture. */
    for(u8 i=0;i<GAME_ENEMIES;i++){
        JungleEnemy *e=&jungle_game.enemies[i];
        if(e->state && JungleEnemyIsBackground(e) && (e->attributes&ENEMY_KIND_MASK)!=ENEMY_BOSS_DOOR)
            add_actor(e->x-(((e->attributes&ENEMY_KIND_MASK)==ENEMY_BOSS_GUN && (e->attributes&1))?8:0),e->y,JungleEnemySprite(e),0);
    }
    draw_opaque_count=jungle_object_count;
    for(u8 seat=0;seat<jungle_game.players;seat++){
        JunglePlayer *p=seat?&jungle_game.player2:&jungle_game.player;
        if(p->state!=2 && (!p->invincible || !(jungle_game.ticks&4)))
            add_actor(p->x,p->y,JunglePlayerPose(p,seat?jungle_game.old_pad2:jungle_game.old_pad)+(seat?192:0),p->facing);
    }
    for(u8 i=0;i<GAME_ENEMIES;i++){
        JungleEnemy *e=&jungle_game.enemies[i];
        if(!e->state || JungleEnemyIsBackground(e))continue;
        add_actor(e->x,e->y,JungleEnemySprite(e),(e->attributes&ENEMY_KIND_MASK)==ENEMY_SUPPLY?0:e->vx<0);
    }
    for(u8 i=GAME_FRIENDLY_BULLETS;i<GAME_BULLETS;i++)if(jungle_game.bullets[i].active==4)
        add_actor(jungle_game.bullets[i].x,jungle_game.bullets[i].y,0x21,0);
    draw_actor_count=jungle_object_count;
    for(u8 i=0;i<GAME_BULLETS;i++){
        JungleBullet *b=&jungle_game.bullets[i];
        if(!b->active || b->active==4 || b->y<16 || b->y>=240 || b->x>=3328)continue;
        u16 camera=jungle_game.camera/4;
        if(b->x/4<camera||b->x/4>=camera+64)continue;
        objects[jungle_object_count++]=(Object){(camera%192)+b->x/4-camera,(b->y-16)/2,1,1,255};
    }
    jungle_actor_count=draw_actor_count;
        asm volatile("" ::: "memory");
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE){after=jungle_logic_ticks;}
    }while(before!=after);
    return (draw_camera/2)&~1U;
}

static inline __attribute__((always_inline)) void compose_impl(u8 layered){
    dirty_top=112;dirty_bottom=0;
    for(u8 i=0;i<bullet_row_count;i++)bullet_head[bullet_rows[i]]=255;
    bullet_row_count=0;
    u16 restored=0;u8 runs=0;
    for(u8 i=0;i<previous_count[back_buffer];i++){
        History *h=&history[back_buffer][i];
        Object *o=objects+i;
        if(layered && i<draw_opaque_count && i<previous_opaque_count[back_buffer] &&
            previous_opaque[back_buffer][i]==o->id && h->x==o->x && h->y==o->y && h->w==o->w && h->h==o->h)continue;
        /* Forward scrolling never revisits discarded physical sprite copies:
         * recycling the column clears both aliases before either is visible.
         * At a wrap, do not erase the old guard and the new viewport together. */
        u8 x=h->x,w=h->w;
        if(x<draw_view_byte){u8 skip=draw_view_byte-x;if(skip>=w)continue;w-=skip;x=draw_view_byte;}
        u16 edge=(u16)draw_view_byte+64;
        if(x>=edge)continue;
        if((u16)x+w>edge)w=edge-x;
        mark(x,h->y,w,h->h);
    }
    if(layered)for(u8 i=0;i<jungle_object_count;i++){
        Object *o=objects+i;History *h=&history[back_buffer][i];
        if(layered && i<draw_opaque_count && i<previous_opaque_count[back_buffer] &&
            previous_opaque[back_buffer][i]==o->id && h->x==o->x && h->y==o->y && h->w==o->w && h->h==o->h)continue;
        mark(o->x,o->y,o->w,o->h);
    }
    else for(Object *o=objects,*end=objects+jungle_object_count;o<end;o++)mark(o->x,o->y,o->w,o->h);
    /* Point projectiles use per-row lists. Build backwards so their original
     * priority is preserved. This works for arbitrary projectile Y values. */
    for(u8 i=jungle_object_count;i>draw_actor_count;){
        Object *o=&objects[--i];u8 bullet=i-draw_actor_count;
        if(bullet_head[o->y]==255)bullet_rows[bullet_row_count++]=o->y;
        bullet_next[bullet]=bullet_head[o->y];bullet_head[o->y]=bullet;
    }
    u8 destination_bank=0;
    u8 destination_high=back_buffer?0x80:0;
    for(u8 y=dirty_top;y<dirty_bottom;y++){
    if(dirty_left[y]<=dirty_right[y] && dirty_left[y+112]<=dirty_right[y+112] &&
        (u16)dirty_left[y+112]<=(u16)dirty_right[y]+8){
        dirty_right[y]=dirty_right[y+112];dirty_left[y+112]=255;dirty_right[y+112]=0;
    }
    for(u8 half=0;half<2;half++){
        u8 index=y+(half?112:0);
        u8 left=dirty_left[index],right=dirty_right[index];
        if(right<left)continue;
        dirty_left[index]=255;dirty_right[index]=0;
        u16 n=(u16)right-left+1;
        u8 initialized=0;
        if(!layered)background_restore(y,left,n);
        Object *end=objects+draw_actor_count;
        u8 object_index=0;
        for(Object *o=objects;o<end;o++,object_index++){
            u8 row=y-o->y;
            if(row>=o->h)continue;
            /* Clip to the selected span, including a coalesced pair. */
            u8 skip=0,count=o->w,x=o->x;
            /* Unchanged opaque patches are cached rather than marking their
             * whole footprint dirty. Clip them to the span dirtied by an
             * overlapping mobile actor or projectile. */
            if(x<left){u8 trim=left-x;if(trim>=count)continue;skip+=trim;count-=trim;x=left;}
            if(x>right)continue;
            if(count>right-x+1)count=right-x+1;
            const u8 *source=sprite_pixels+object_offsets[object_index]+(u16)row*object_stride[object_index]+skip;
            u8 opaque=layered && o->id>=OPAQUE_SPRITE_FIRST;
            /* An opaque gun can supply the entire clean span. This avoids
             * restoring pixels that would immediately be overwritten. */
            if(layered && !initialized){
                if(opaque && x==left && count>=n){memcpy_P(work,source,n);initialized=1;continue;}
                background_restore(y,left,n);initialized=1;
            }
            if(opaque)memcpy_P(work+x-left,source,count);
            else JungleBlit(work+x-left,source,count);
        }
        if(layered && !initialized)background_restore(y,left,n);
        for(u8 bullet=bullet_head[y];bullet!=255;bullet=bullet_next[bullet]){
            Object *o=&objects[draw_actor_count+bullet];
            if(o->x>=left&&o->x<=right)work[o->x-left]=0xee;
        }
        write_stage_row(destination_bank,((u16)(destination_high+y)<<8)|left,n);
        restored+=n;runs++;
        service_audio();
    }
    }
    for(u8 i=0;i<jungle_object_count;i++){
        Object *o=&objects[i];history[back_buffer][i]=(History){o->x,o->y,o->w,o->h};
    }
    if(layered)for(u8 i=0;i<draw_opaque_count;i++)previous_opaque[back_buffer][i]=objects[i].id;
    previous_opaque_count[back_buffer]=draw_opaque_count;
    previous_count[back_buffer]=jungle_object_count;
    jungle_last_restore_bytes=restored;
    jungle_last_restore_runs=runs;
}
/* Compile the ordinary mobile-only path without opaque clipping/cache
 * branches. The original full-level streaming budget depends on this path. */
static void __attribute__((noinline,optimize("O3"))) compose_mobile(void){compose_impl(0);}
static void __attribute__((noinline,optimize("O3"))) compose_layered(void){compose_impl(1);}
static void compose(void){
    if(draw_opaque_count||previous_opaque_count[back_buffer])compose_layered();
    else compose_mobile();
}

static u16 field_clock(void){
    u16 value;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){value=jungle_fields;}
    return value;
}
static void wait_runtime_field(void){
    u16 tick=field_clock();
    while(field_clock()==tick)service_audio();
}

#include "font.h"
static void text_row(u8 y,u8 top,const char *text,u8 selected){
    if(y<top || y>=top+7)return;
    u8 row=y-top,x=8;
    if(selected)work[1]=0xee;
    for(u8 i=0;i<19;i++,x+=6){
        u8 ch=pgm_read_byte(text+i);if(!ch)break;
        u8 glyph=ch>='A'&&ch<='Z'?ch-'A':(ch>='0'&&ch<='9'?ch-'0'+26:255);
        if(glyph==255)continue;
        for(u8 dx=0;dx<5;dx++)if(pgm_read_byte(menu_font+glyph*5+dx)&(1<<row))
            work[(x+dx)/2]|=(x+dx)&1?14:224;
    }
}
static void menu_draw(void){
    /* Menu rows use the same packed SPI framebuffer and scene palette. */
    for(u8 y=0;y<112;y++){
        memset(work,0x11,64);
        text_row(y,8,PSTR("CONTRA JUNGLE"),0);
        if(runtime_mode==3){
            text_row(y,40,PSTR("UZENET CONNECTING"),0);
            text_row(y,56,PSTR("WAITING FOR PARTNER"),0);
            text_row(y,88,PSTR("SELECT TO CANCEL"),0);
        }else if(runtime_mode==1 || runtime_mode==2){
            text_row(y,40,jungle_game.boss_phase==9?PSTR("JUNGLE CLEAR"):PSTR("GAME OVER"),0);
            text_row(y,64,PSTR("START TO RETRY"),0);
        }else if(network_error){
            text_row(y,32,PSTR("NETWORK STOPPED"),0);
            text_row(y,48,PSTR("CHECK UNTOOL LINK"),0);
            text_row(y,80,PSTR("START TO RETURN"),0);
        }else{
            text_row(y,32,PSTR("ONE PLAYER"),menu_choice==0);
            text_row(y,48,PSTR("TWO LOCAL PLAYERS"),menu_choice==1);
            text_row(y,64,PSTR("TWO UZENET PLAYERS"),menu_choice==2);
            text_row(y,88,PSTR("UP DOWN AND START"),0);
        }
        write_stage_row(0,((u16)(back_buffer?0x80:0)+y)<<8,64);service_audio();
    }
    WaitVsync(1);
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
        video_high=back_buffer?0x80:0;video_row_base=video_high;video_row_limit=video_high+112;video_xbyte=0;
    }
    back_buffer^=1;menu_changed=0;
}
static void game_begin(u8 players){
    jungle_loading=1;JungleGameStart(players);runtime_mode=1;
    last_window_camera=65535;prepare_window(0);
}

int main(void){
    jungle_draw_period=2;
    JungleGameInit();
    for(u8 i=0;i<24;i++)window_columns[i]=i;
    jungle_stream_column=24;
    memset(bullet_head,255,sizeof(bullet_head));
    memset(dirty_left,255,sizeof(dirty_left));
    ApuReset();pcm_tail=(u16)pcm_ring;pcm_head=511;pcm_head_address=(u16)pcm_ring+pcm_head;
    jungle_error=load_assets();
    if(jungle_error)for(;;){}
    audio_due=1;service_audio();
    SetUserPostVsyncCallback(audio_tick);
    /* A monolithic 224-line raster must start at the next frame's first
     * visible line. Enabling it halfway through an existing field would run
     * an entire picture with too few sync pulses left in that field. */
    while(sync_phase && sync_pulse>7){}
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
        /* Loading intentionally leaves the silent ring unserviced. Begin
         * underrun accounting only after the runtime producer is active. */
        pcm_tail=(u16)pcm_ring;pcm_head=511;pcm_head_address=(u16)pcm_ring+511;
        pcm_underruns=0;video_high=0;video_row_base=0;video_row_limit=112;runtime_ready=1;video_ready=1;
    }
    back_buffer=1;
    u16 last=0,last_present=0;
    for(;;){
        service_audio();
        if(runtime_mode==3 && network_phase>=NET_ROOM && network_phase<NET_FAILED){
            runtime_mode=2;last_window_camera=65535;prepare_window(0);
        }
        u8 pad=GamePad(0),pressed=pad&~old_pad;old_pad=pad;
        if(runtime_mode==2 && (network_phase==NET_FAILED || (pad&48)==48)){
            runtime_mode=0;NetworkClose();menu_changed=1;
        }else if(runtime_mode==1 && (pad&48)==48){runtime_mode=0;menu_changed=1;}
        if(!runtime_mode || runtime_mode==3){
            if(runtime_mode==3 && ((pad&32)||network_phase==NET_FAILED)){
                runtime_mode=0;NetworkClose();menu_changed=1;
            }
            if(!runtime_mode){
                if(network_error){if(pressed&16){network_error=0;menu_changed=1;}}
                else if(pressed&12){menu_choice=(menu_choice+((pressed&4)?1:2))%3;menu_changed=1;}
                else if(pressed&16){
                    if(menu_choice<2)game_begin(menu_choice+1);
                    else{runtime_mode=3;menu_draw();NetworkJoin();menu_changed=1;}
                }
            }
            if(!runtime_mode || runtime_mode==3){
                if(menu_changed)menu_draw();
                WaitVsync(1);continue;
            }
        }
        u8 ended=jungle_game.boss_phase==9 || (jungle_game.player.state==2 &&
            (jungle_game.players==1 || jungle_game.player2.state==2));
        if(ended){
            if(!result_screen){result_screen=1;menu_draw();}
            wait_runtime_field();continue;
        }
        if(result_screen){result_screen=0;last_window_camera=65535;prepare_window(jungle_game.camera);}
#if !CONTRA_RELEASE
        if(tour_request){tour_load();continue;}
        if(tour_active){service_audio();tour_draw();continue;}
#endif
        u16 tick=field_clock();
        jungle_compose_fields=tick-last;last=tick;
        if(jungle_compose_fields>jungle_max_compose_fields)jungle_max_compose_fields=jungle_compose_fields;
        service_audio();
        u16 camera=make_objects();
        prepare_window(camera*2);
        stream_update(camera*2);
        asm volatile(".global JungleComposeStart\nJungleComposeStart:" ::: "memory");
        compose();
        service_audio();
        while((u16)(field_clock()-last_present)<jungle_draw_period)service_audio();
        WaitVsync(1);
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
            video_bank=0;video_high=back_buffer?0x80:0;
            video_row_base=video_high;video_row_limit=video_high+112;
            video_xbyte=(camera/2)%192;front_camera_world=camera*2;jungle_presented++;
            u16 elapsed=jungle_fields-last_present;
            if(!jungle_transition && elapsed>jungle_draw_period)jungle_late_draws++;
            jungle_transition=0;
            last_present=jungle_fields;
        }
        asm volatile(".global JunglePresented\nJunglePresented:");
        back_buffer^=1;
    }
}
