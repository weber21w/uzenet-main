/* GPL-3.0-or-later. Adapted from SFA2/walk_display/main.c.
 * Restore dirty spans from a clean stage; blend both actors into a back buffer.
 */
#include <uzebox.h>
#include <string.h>
#include <avr/pgmspace.h>
#include <spiram.h>
#include <petitfatfs/pff.h>
/* Per-function GCC passes that build these functions smaller than the
   global -Os set in tools/build.py (measured with the linked ROM). */
#define SIZE_TUNED(passes) __attribute__((optimize(passes)))
/* Size choices measured on the normal ROM. The network ROM keeps its own:
   there the same choices save nothing and deepen the stack past its guard. */
#if MK_NETWORK
#define NORMAL_ROM(...)
#else
#define NORMAL_ROM(...) __VA_ARGS__
#endif
#include "assets.h"
#include "world_assets.h"
#include "psx_world_assets.h"
#include "fatality_assets.h"
#include "boss_assets.h"
#include "boss_timing.h"
#include "throw_victim_assets.h"
extern u8 walk_palette[],walk_cache[];
extern volatile u8 sync_phase,sync_pulse;
extern void WalkSpiBlit(u8 bank,u16 address,u8 *dst,u8 bytes);
extern void WalkSpiBlitMirror(u8 bank,u16 address,u8 *dst,u8 bytes);
volatile u8 walk_ready,walk_error,walk_busy,walk_missed,mk_deadline_work;
volatile u8 mk_load_bitmap[20],mk_load_pixel;
static u16 load_fraction;
/* The progress raster is shown only while loading. Fights reuse its 20 bytes
 * for screen shake, the combo message and CPU decisions; Loading clears it.
 * tools/check_port.py maps these names for the emulator checks. */
typedef struct {
    u8 shake,shake_left,shake_shown; /* native pixels, bit7 while displaced */
    u8 combo_message[2],combo_age,combo_side,draw_combo[2],combo_damage[2];
    u8 cpu_tick,cpu_plan,cpu_guard,cpu_seen,cpu_special_cooldown;
    u8 invisible[2],shot_skip[2]; /* Smoke's invisibility; the rope's pixels hidden behind him */
} FightRam;
_Static_assert(sizeof(FightRam)<=20,"Fight state must fit the loading raster");
#define fight ((volatile FightRam *)mk_load_bitmap)
#define mk_shake (fight->shake)
#define mk_shake_left (fight->shake_left)
#define shake_shown (fight->shake_shown)
#define mk_combo_message (fight->combo_message)
#define mk_combo_message_age (fight->combo_age)
#define combo_side (fight->combo_side)
#define mk_invisible (fight->invisible)
#define shot_skip (fight->shot_skip)
#define draw_combo (fight->draw_combo)
#define mk_combo_damage (fight->combo_damage)
#define cpu_tick (fight->cpu_tick)
#define cpu_plan (fight->cpu_plan)
#define cpu_guard (fight->cpu_guard)
#define cpu_seen (fight->cpu_seen)
#define cpu_special_cooldown (fight->cpu_special_cooldown)
s16 mk_x[2]={16,96};
u8 mk_fighter[2]={1,2},mk_stage=1;
volatile u8 mk_roster[2];
volatile u8 mk_ladder_match;
static u8 boss_music_overwritten,boss_motion[2]={255,255},boss_tick[2];
static u8 victim_art_loaded=255;
volatile u16 mk_stage_shown;
static u16 stage_pose,buffer_pose[2]={65535,65535},background_tick;
static u8 clock_stage=255,row_end;
/* Source animation tables already include the ROM's repeated video fields. */
u16 mk_game_ticks;
s32 mk_camera; /* Native 16.16 worldtlx, independent of fighter space. */
/* Selection and the sole stage-cycle producer keep these indices canonical. */
static NORMAL_ROM(__attribute__((noinline))) s16 StageInitial(void){return (s16)pgm_read_word(&psx_world[mk_stage].initial);}
static __attribute__((noinline)) s16 StageLeft(void){return (s16)pgm_read_word(&psx_world[mk_stage].left);}
static __attribute__((noinline)) s16 StageRight(void){return (s16)pgm_read_word(&psx_world[mk_stage].right);}
static s16 draw_camera;
static s16 ScreenX(s16 world){return world-draw_camera;}
volatile u8 mk_front_player; /* MKJOY FRONT_Z/BACK_Z; player1 starts in front. */
volatile u8 mk_motion[2]; /* 0 idle, 1 backward, 2 forward */
extern volatile u8 mk_reaction[2];
volatile u16 mk_presentations;
volatile u8 mk_shown[9]; /* stage,x0,x1, low pose bytes, flips, fighters; full identities: draw_stamps */
volatile u8 walk_front=61;
u8 walk_scanrows[WALK_HEIGHT*3+3];
static u8 back=62,line,stage,flip[2];
static s16 x[2];
u8 row[80] __asm__("mk_row_scratch") __attribute__((externally_visible));
/* A draw may span two video fields while the queued process clock advances. */
static u8 draw_front,draw_frozen,draw_timer,draw_stamina[2],draw_shown[9];
static u8 render_tick;
static u32 draw_address[2];
static s16 draw_x[2];
static u8 draw_width[2],draw_y[2];
static u8 draw_height[2];
static u8 valid[2],buffer_stage[2]={255,255},full,effects_dirty;
/* Exact sprite identity per framebuffer. The unused cache tail ends at the
 * input FIFO; frozen remapping/loader scratch occupy only its low prefix. */
typedef struct __attribute__((packed)){u16 picture;s16 x;u8 y,height;} DrawStamp;
_Static_assert(sizeof(DrawStamp)==6,"Framebuffer identity cache layout");
#define draw_stamps ((DrawStamp *)(walk_cache+168))
#define buffer_stamina ((u8 (*)[2])(walk_cache+24))
static __attribute__((noinline)) u8 StampUpdate(void *previous,const void *current){
    u8 changed=memcmp(previous,current,6)!=0;
    memcpy(previous,current,6);return changed;
}
/* HUD rows 2..14 never contain actors; keep history only for rows 15..125. */
static u8 bounds[2][2][111][2],current_bounds[2][124][2];
static u8 direction[2]={0,1},sample[2],mk_idle_age[2],oldfighter[2]={255,255};
static u8 oldmotion[2];
static u16 previous[2],previous2[2];
void AudioBusWait(u16 n);
static __attribute__((noinline)) void Read(u32 a,void *dst,u16 n){
    /* The inherited SPI primitive treats zero as a 65536-byte transfer. */
    if(!n){__asm__ __volatile__(".global mk_empty_read\nmk_empty_read:" ::: "memory");return;}
    /* Native gameplay tables also share SPI with scanout. Reuse SFA2's
       audio bus guard even when simulation crosses into a video field. */
    u8 busy=walk_busy;if(!busy)AudioBusWait(n);walk_busy=busy?busy:1;
    SpiRamReadInto(a>>16,(u16)a,dst,n);walk_busy=busy;
}
static u16 LegacyWord(u32 address){u16 p;Read(address,&p,2);return p;}
/* Entry n of a u32 table in SPI. */
static __attribute__((noinline)) u32 SpiLong(u32 table,u16 n){u32 v;Read(table+n*4,&v,4);return v;}
#include "audio.inc"
#include "controls.inc"
/* MKFX shake_a11/es_sub. The world is displaced for three fields, put back
 * for three, `cycles` sleeps in all; a newer shake kills the running one.
 * Only the scanout row table moves, so no picture is redrawn. */
static void ShakeStart(u8 pixels,u8 cycles){mk_shake=pixels|128;mk_shake_left=cycles*3;}
static void ShakeStep(void){
    if(mk_shake_left){
        if(!(--mk_shake_left%3))mk_shake^=128;
        if(!mk_shake_left)mk_shake=0;
    }
}
/* Native pixels on the 2/3 vertical projection: 3,4,5,6,8,10 -> 2,3,3,4,5,7. */
static u8 ShakeRows(void){u8 s=mk_shake;return s&128?((s&127)*2+1)/3:0;}
/* MKREACT shake_n_sound: shake_a11(6,6), then rsnd_ground. */
static void GroundImpact(u8 i){ShakeStart(6,6);AudioHit(46+(mk_game_ticks&3),i);}
static void ComboReset(u8 i);
static void BloodHit(u8 target,u8 flip,u8 heavy,u8 low);
static void BloodStep(void);
static void BloodReset(void);
#include "fighters.inc"
#include "combat.inc"
#include "sequence.inc"
static void WorldRow(u8 lo,u8 hi);
#include "hud.inc"
#include "projectiles.inc"
#include "blood.inc"
#if MK_NETWORK
#include "network.inc"
#else
#include "cpu.inc"
#endif
#include "world.inc"
static void PauseRows(u8 bank);
#include "frontend.inc"
#include "commercial.inc"
#include "bosses.inc"
#include "psx.inc"
#if MK_ASSET_BYTES > MK_AUDIO_BASE || MK_FRONT_BYTES > MK_AUDIO_BASE
#error Graphics must not overlap the resident audio bank
#endif
/* SFA2 CopyDiskBank: one sector read, then raster-safe 128-byte SPI writes.
 * The compositor's inactive bounds scratch holds the sector, not extra SRAM. */
static u8 graphics_loaded;
_Static_assert(sizeof(bounds)>=512,"sector buffer exceeds inactive compositor scratch");
static void LoadProgress(u16 n,u16 step){
    load_fraction+=n;
    while(load_fraction>=step&&mk_load_pixel<160){
        load_fraction-=step;
        mk_load_bitmap[mk_load_pixel/8]|=128>>(mk_load_pixel&7);mk_load_pixel++;
    }
}
SIZE_TUNED("tree-loop-im") static __attribute__((noinline)) u8 CopyDiskBank(u32 source,u32 address,u32 bytes,u16 step){
    u8 *buffer=(u8 *)bounds+sizeof(bounds)-512;
    if(pf_lseek(61952UL+source)!=FR_OK)return 6;
    while(bytes){
        u16 amount=512-(((FATFS *)walk_cache)->fptr&511);UINT got;
        if(bytes<amount)amount=bytes;
        if(pf_read(buffer,amount,&got)!=FR_OK||got!=amount)return 5;
        u8 *next=buffer;
        while(amount){
            u8 n=amount>128?128:amount;
            SpiRamWriteFrom(address>>16,(u16)address,next,n);
            address+=n;bytes-=n;amount-=n;next+=n;LoadProgress(n,step);
            __asm__ __volatile__(".global mk_loading_progress\nmk_loading_progress:" ::: "memory");
        }
    }
    return 0;
}
typedef struct {u32 source,address,bytes;} LoadPlan;
SIZE_TUNED("no-split-wide-types") static __attribute__((noinline)) void LoadPlanGet(u8 frontend,u8 bank,LoadPlan *p){
    u32 skip=0;
    p->source=MK_ASSET_BYTES+MK_FRONT_BYTES;
    if(!bank){
        p->source=frontend==1?MK_ASSET_BYTES:0;p->address=0;
        p->bytes=frontend==2?0:frontend==1?MK_FRONT_BYTES:graphics_loaded?MK_FRONT_BYTES:MK_ASSET_BYTES;
        if(frontend==1)skip=boot_loaded<p->bytes?boot_loaded:p->bytes;
    }else if(bank==1){
        p->address=MK_AUDIO_BASE;p->bytes=mk_audio_loaded?0:MK_AUDIO_RESIDENT_BYTES;
        if(!mk_audio_loaded&&frontend==1&&boot_loaded>MK_FRONT_BYTES)skip=boot_loaded-MK_FRONT_BYTES;
    }else if(bank==2){
        u8 music=mk_stage%3;
        p->address=MK_MUSIC_SLOT;
        p->source+=pgm_read_dword(&mk_audio_disk_offsets[music]);
        p->bytes=frontend==1||mk_loaded_music==music?0:pgm_read_dword(&mk_audio_lengths[music]);
    }else{
        u8 arena=mk_stage;
        p->address=MK_WORLD_SLOT;
        u32 start=pgm_read_dword(&mk_world_offsets[arena]);
        p->source+=MK_AUDIO_BYTES+start;
        p->bytes=frontend==1||mk_world_loaded==arena?0:pgm_read_dword(&mk_world_offsets[arena+1])-start;
    }
    p->source+=skip;p->address+=skip;p->bytes-=skip;
}
static u8 Load(u8 frontend){
    if(!mk_audio_loaded)graphics_loaded=0;
    FATFS *fs=(FATFS *)walk_cache;
    if(pf_mount(fs)!=FR_OK)return 1;
#if MK_SKIP_INTRO
    if(!mk_audio_loaded&&SpiRamInitGetSize()<64)return 2;
#endif
    if(pf_open("UMK3.UZE")!=FR_OK)return 3;
    if(fs->fsize!=61952UL+MK_ASSET_BYTES+MK_FRONT_BYTES+MK_AUDIO_BYTES+MK_WORLD_BYTES+MK_FATALITY_BYTES+MK_BOSS_BYTES+(MK_SKIP_INTRO?0:MK_COMMERCIAL_BYTES))return 4;
    /* Walk the same four regions for sizing and copying. Keep their cache
       and boot-prefetch rules together instead of duplicating32-bit math. */
    LoadPlan p;u32 total=0;
    for(u8 bank=0;bank<4;bank++){LoadPlanGet(frontend,bank,&p);total+=p.bytes;}
    u16 step=total/160+1;
    for(u8 bank=0;bank<4;bank++){
        LoadPlanGet(frontend,bank,&p);
        if(p.bytes){u8 result=CopyDiskBank(p.source,p.address,p.bytes,step);if(result)return result;}
        if(!bank){if(!frontend)graphics_loaded=1;}
        else if(bank==1)mk_audio_loaded=1;
        else if(frontend!=1){if(bank==2)mk_loaded_music=mk_stage%3;else mk_world_loaded=mk_stage;}
    }
    if(frontend!=1){mk_camera=(s32)StageInitial()*65536L;mk_world_tick=0;}
    /* Fights, and a stage change between rounds (2), use the stage's
     * palette; the front end uses the shared one. */
    Read(frontend==1?0:MK_WORLD_PALETTE,walk_palette,16);
    return 0;
}
static void FighterPose(u8 i,s8 movement){
        if(mk_native_jump[i])mk_movement_step[i]++;
        if(mk_reaction[i]){mk_motion[i]=mk_action[i]==3?5:20;return;}
        if(mk_timeout&&mk_round_state&&i!=mk_round_winner){mk_ending_done[i]=1;mk_motion[i]=12;return;}
        if(mk_round_state==5&&i!=mk_round_winner){mk_motion[i]=12;return;}
        if(ThrowPose(i))return;
        if((mk_round_state==1||mk_round_state==2||mk_round_state==6||mk_round_state==7)&&(mk_damage[i]>=100||mk_round_state!=1)){
            
            if(mk_damage[i]>=100){PsxReactionStart(i,55);mk_motion[i]=6;}
            else{PsxVictoryStep(i);mk_motion[i]=7;}
            return;
        }
        if(BossActionPose(i))return;
        if(mk_action[i]>=ACT_FALL){
            SkillPose(i);mk_motion[i]=16+mk_action[i];return;
        }
        if(CanControl(i)&&mk_stance[i]){if(!mk_native_jump[i])MovementPose(i);mk_motion[i]=7+mk_stance[i];return;}
        /* Supported action3 always owns a native reaction and returned
           above. Ordinary punches/kicks use only the native strike path. */
        if(mk_action[i]){StrikePose(i);mk_motion[i]=mk_action[i]+2;return;}
        u8 action=movement?(((movement<0)==attack_facing[i])?2:1):0;
        if(mk_fighter[i]!=oldfighter[i]||action!=oldmotion[i]){
            if(!action&&oldmotion[i]!=255)NativeIdleEnter(i);
            mk_idle_age[i]=0;oldfighter[i]=mk_fighter[i];oldmotion[i]=action;
        }else if(!action){
            if(++mk_idle_age[i]>pgm_read_byte(psx_idle_fields+PsxOwnSlot(i)))mk_idle_age[i]=1;
        }
        mk_motion[i]=action;
}
static void Simulation(void){
    mk_input_playback=1;dispatch_hit=0;
    FighterFlags();
    u8 input_mode[2]={NativeInputMode(0),NativeInputMode(1)};
    for(u8 i=0;i<2;i++)if(mk_movement_done[i]==3)mk_movement_done[i]=0;
    for(u8 i=0;i<2;i++)native_velocity[i]=command_velocity[i];
    RoundStep();
    mk_game_ticks++;ShakeStep();
    if(++mk_world_tick==MK_WORLD_PERIOD)mk_world_tick=0;
    for(u8 i=0;i<2;i++)PsxObjectPicture(i,0);
    BloodStep();BannerStep();
    BossControls();
#if !MK_NETWORK
    CpuStep();
#endif
    u16 keys[2]={CombatKeys(0),CombatKeys(1)};
    u16 edge=keys[0]&~previous[0];
    u16 close[2]={keys[0]&~previous[0]&~previous2[0],keys[1]&~previous[1]&~previous2[1]};

    for(u8 i=0;i<2;i++)MotionInput(i,keys[i],close[i]);
    /* MOVES switch handlers accept and choose specials before fighter
       processes run. fastxfer from an earlier hit/throw may supersede them. */
    for(u8 i=0;i<2;i++){
        u8 cmd=CanControl(i)&&!(input_mode[i]&128)&&!(keys[i]&BTN_SELECT)?SpecialInput(i,keys[i],close[i]):0;
        special_choice[i]=cmd;
    }


    s8 movement[2]={0,0};u8 left_player=mk_x[0]>mk_x[1]?1:0;
    for(u8 n=0;n<2;n++){
        u8 i=n^dispatch_first;
        u8 cmd=special_choice[i];
        if((cmd&63)&&!(NativeInputMode(i)&128)){
            mk_strike_kind[i]=special_kind[i];
            StartAction(i,cmd&63);
        }
        /* fastxfer replaces this wake, including any pending terminal return. */
        if(!react_pending[i]){PsxComboFinish(i);PsxPunchFinish(i);PsxCastFinish(i);PsxNormalFinish(i,keys[i]);}
        if(!mk_action[i])mk_air_chain[i]=0;
        u8 entering=PsxReactionDispatch(i);if(!entering)PsxReactionStep(i,keys[i]);
        ThrowCleanup();
        MovementInput(i,keys[i],close[i]);
        /* react_xfer_him cancels the earlier switch transfer, even when
           ccp3 immediately returns into a non-reacting block loop. */
        if(!entering)CombatInput(i,close[i],input_mode[i]);
        ThrowVisit(i);
        MechanicsStep(i,entering);PsxObjectPicture(i,1);ExtendedContacts(i,0);PsxCornerTransfer();
        RunStep(i,keys[i]);
        if((mk_button_mode[i]&64)&&CanControl(i)&&!mk_action[i]&&!mk_reaction[i]&&!mk_native_jump[i])NativeGroundEntry(i,keys[i]);
        previous2[i]=previous[i];previous[i]=keys[i];
        if(!CanControl(i)||(mk_action[i]&&!AirAttack(i))){
            /* Attack/reaction locks movement until native recovery completes. */
        }else if(mk_native_jump[i]){
            /* flight_call's requested velocity persists through its sleeps. */
        }else if(mk_stance[i]){
            /* Ground transition sleeps own their movement lock. */
        }else if(mk_movement_done[i]==3){
            /* A process just returned to JOY_ENTRY: wait for its first wake. */
        }else if(mk_running[i]){
            movement[i]=mk_x[i]>mk_x[1-i]?-1:1;
        }else{
            u16 horizontal=keys[i]&(BTN_LEFT|BTN_RIGHT);
            /* WALKWAKE retains its original direction until that key opens. */
            if(oldmotion[i]==1||oldmotion[i]==2)horizontal=((oldmotion[i]==2)^attack_facing[i])?BTN_RIGHT:BTN_LEFT;
            if(horizontal&BTN_RIGHT){WalkMove(i,1);movement[i]=1;}
            else if(horizontal&BTN_LEFT){WalkMove(i,-1);movement[i]=-1;}
        }

        FighterPose(i,movement[i]);PsxObjectPicture(i,0);
        CloneStep(i);ProjectileStep(i);ExtendedContacts(i,1);PsxCornerTransfer();
        AudioService(); /* Keep the 25 ms decoder rings fed during catch-up. */
    }
    if((!mk_round_state||(mk_round_state==5&&dispatch_hit))&&(mk_damage[0]>=100||mk_damage[1]>=100))ResolveRound();
    RunBars();CameraStep();if(mk_no_repell)mk_no_repell--;GroundSeparation(left_player);NativePhysics();ThrowPhysics();NativeJumpPhysics();PsxPropPhysics();PsxReactionPhysics();ProjectilePhysics();for(u8 i=0;i<2;i++)x[i]=((PsxRootX(i)-(s16)(mk_camera>>16)-48)>>1)&~1;
    mk_input_playback=0;
    /* The nop keeps this marker off the input loop's own exit test. */
    __asm__ __volatile__(".global mk_simulated\nmk_simulated: nop" ::: "memory");
 }
NORMAL_ROM(SIZE_TUNED("no-tree-sink")) static void ConsumeInput(void){
    walk_busy=0;
    /* Consume the samples already published; later ISR samples wait. */
    u8 stop=input_queue.head;
    while(input_queue.tail!=stop){
#if MK_NETWORK
        /* Each local sample buys one agreed step: both seats' pads and the
           step count replace the local pads and raster clock. The match end
           is decided by the simulation, so both consoles stop on the same step. */
        if(mk_net_failed||mk_match_done)return;
        if(!NetworkExchange((InputQueuePop(&input_queue)&4095)|(mk_sfx!=255?0x8000:0)))return;
        mk_input_raw[0]=mk_net_keys[0]&~(BTN_START|BTN_SELECT);mk_input_raw[1]=mk_net_keys[1]&~(BTN_START|BTN_SELECT);
        u16 irq=mk_net_step++;
#else
        mk_input_raw[1]=input_queue.second[input_queue.tail&(INPUT_QUEUE_SIZE-1)];
        u16 captured=InputQueuePop(&input_queue);
        u16 irq;
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE){irq=input_irq_tick;}
        irq-=(irq-(captured>>12))&15;
#endif
        /* floor(irq*55/60), retaining the original WORD irq rollover.
           The quotient/remainder form avoids32-bit division on the AVR. */
        mk_input_phase=irq%12;
        u16 tick=irq-irq/12-(mk_input_phase!=0);
        mk_input_elapsed=tick-mk_input_clock;mk_input_clock=tick;
        mk_input_tick=mk_input_phase!=1;
#if !MK_NETWORK
        mk_input_raw[0]=captured&4095;
#endif
        __asm__ __volatile__(".global mk_input_ready\nmk_input_ready:" ::: "memory");
        Simulation();
#if MK_NETWORK
        if(!(mk_net_step&63))NetworkCheck();
#endif
    }
}
SIZE_TUNED("no-tree-vrp") static void Prepare(void){
    draw_camera=mk_camera>>17;draw_front=mk_front_player;draw_frozen=0;
    draw_timer=mk_timer;memcpy(draw_stamina,(const void *)mk_stamina,2);
    WorldPrepare();AudioMusic(stage%3);
    /* Only Read owns the SPI bus here. Bounds/pose preparation may outlast
       blanking; scanout can run between its individually guarded transfers. */
    u8 actor_dirty=0;
    for(u8 i=0;i<2;i++){
        u16 picture=65535;
        memset(current_bounds[i],0,248);draw_x[i]=x[i];
        MkCombatPose p;picture=PsxPose(i,&p);draw_shown[3+i]=picture;
        draw_height[i]=p.height;
        draw_width[i]=p.width;draw_x[i]+=(flip[i]?48-p.width-p.x:p.x);
        draw_y[i]=38+p.y;
        /* One stored orientation; Span mirrors a flipped fighter. */
        draw_address[i]=p.offset;
        Read(p.offset+(u16)(p.width/2)*p.height,current_bounds[i]+draw_y[i]-2,(u16)p.height*2);
        mk_draw_air[i]=0;
        s16 h=(PsxControlled(i)||mk_action[i]==ACT_THROWN||mk_air_chain[i]||(mk_reaction[i]&&mk_action[i]==ACT_FALL))?-mk_prop_y[i]*2/3:mk_native_jump[i]?-(s16)mk_native_y[i]*2/3:mk_launch_height[i]?mk_launch_height[i]:mk_jump_height[i];
        /* Positive native Y (including the final collapse body adjustment)
           must reach scanout too. Zero elevation needs no span translation. */
        if(h){
            if(h>=124)memset(current_bounds[i],0,248);
            else if(h>=0){memmove(current_bounds[i],current_bounds[i]+h,248-h*2);memset(current_bounds[i]+124-h,0,h*2);}
            else{u8 d=-h;memmove(current_bounds[i]+d,current_bounds[i],248-d*2);memset(current_bounds[i],0,d*2);}
            s16 top=(s16)draw_y[i]-h;
            if(top<2){u8 clipped=2-top;if(clipped>draw_height[i])clipped=draw_height[i];draw_address[i]+=(u16)clipped*(draw_width[i]/2);draw_height[i]-=clipped;draw_y[i]=2;}
            else draw_y[i]=top>126?126:top;
            if(draw_y[i]+draw_height[i]>126)draw_height[i]=126-draw_y[i];
            mk_draw_air[i]=h;
        }
        /* Invisible Smoke shows only while he reacts to a hit. */
        if((mk_invisible[i]&1)&&!mk_reaction[i]){memset(current_bounds[i],0,248);draw_height[i]=0;}
        /* The status strip overlays even tall victory effects. */
        memset(current_bounds[i],0,26);
        /* Store clipped screen-space spans in both current and history slots. */
        u8 bottom=draw_y[i]+draw_height[i]-2;if(bottom>124)bottom=124;
        for(u8 y=draw_y[i]<10?8:draw_y[i]-2;y<bottom;y++){
            u8 *b=current_bounds[i][y];if(b[0]==b[1])continue;
            u8 left=b[0],right=b[1];
            if(flip[i]){left=draw_width[i]-b[1];right=draw_width[i]-b[0];}
            s16 lo=draw_x[i]+left,hi=draw_x[i]+right;
            lo=lo<0?0:lo>160?160:lo;hi=hi<0?0:hi>160?160:hi;
            b[0]=lo;b[1]=hi;
        }
        if(mk_action[i]==ACT_FROZEN){picture|=16384;draw_frozen|=1<<i;}
        if(i!=mk_front_player)picture|=8192;
        DrawStamp current={picture,draw_x[i],draw_y[i],draw_height[i]};
        DrawStamp *previous=&draw_stamps[(back-61)*2+i];
        u8 changed=StampUpdate(previous,&current);
        if(!valid[back-61]||changed)actor_dirty|=i+1;
    }
    full=!valid[back-61]||buffer_stage[back-61]!=stage||buffer_camera[back-61]!=(s16)(mk_camera>>17);
    /* Consume the old actor history once, in place, as dirty unions. Span
     * still blends both current actors when either overlaps a changed area.
     * Present restores this storage to the new unmerged history. */
    if(!full)for(u8 i=0;i<2;i++){
        u8 *previous=bounds[back-61][i][0],*current=current_bounds[i][13];
        u8 dirty=actor_dirty&1;actor_dirty>>=1;
        for(u8 y=0;y<111;y++){
            u8 lo=160,hi=0;
            if(dirty){
                if(current[0]!=current[1]){lo=current[0];hi=current[1];}
                if(previous[0]!=previous[1]){
                    if(previous[0]<lo)lo=previous[0];
                    if(previous[1]>hi)hi=previous[1];
                }
            }
            *previous++=lo;*previous++=hi;current+=2;
        }
    }
    hud_dirty=full;
    hud_round=mk_round_wins[0]|(mk_round_wins[1]<<2);
    BannerPrepare();ProjectilePrepare();BloodPrepare();
    draw_shown[0]=stage;
    for(u8 i=0;i<2;i++){draw_shown[1+i]=x[i];draw_shown[5+i]=flip[i];draw_shown[7+i]=mk_fighter[i];}
    if(buffer_round[back-61]!=hud_round||buffer_timer[back-61]!=draw_timer)hud_dirty=1;
    effects_dirty=full?4:0;
    for(u8 i=0;i<2;i++){
        hud_health[i]=mk_damage[i]>=100?0:100-mk_damage[i];
        if(buffer_health[back-61][i]!=hud_health[i])hud_dirty=1;
        if(mk_projectile[i]||sky_break[i]||old_shot_height[back-61][i]||(shot_dirty&(4<<i)))effects_dirty|=1;
        if(mk_blood_age[i]||blood_old_active[back-61][i])effects_dirty|=2;
        if(buffer_stamina[back-61][i]!=draw_stamina[i]/2)effects_dirty|=4;
    }
    line=full?0:2;
    row_end=full?128:126;
    if(hud_dirty&&line>2)line=2;
    walk_busy=0;
    ReptilePrepare();
}
static void Span(u8 lo,u8 hi){
    u8 n=(hi-lo)/2;u16 offset=(u16)line*80+lo/2;
    WorldRow(lo,hi);
    ProjectileBlit(lo,hi,1); /* MKPROP clone Z0, behind the fighter objects. */
    if(line>=15&&line<126)for(u8 layer=0;layer<2;layer++){
        u8 i=layer^draw_front^1;
        u8 *edge=current_bounds[i][line-2];
        if(edge[0]==edge[1])continue;
        u8 left=edge[0]>lo?edge[0]:lo,right=edge[1]<hi?edge[1]:hi;
        if(right<=left)continue;
        u8 bytes=(right-left)/2,*dst=row+(left-lo)/2,mirror=flip[i];
        u32 a=draw_address[i]+(u16)(line-draw_y[i])*(draw_width[i]/2)+(mirror?draw_x[i]+draw_width[i]-right:left-draw_x[i])/2;
        if(draw_frozen&(1<<i))FrozenBlit(a,dst,bytes|(mirror<<7));
        else (mirror?WalkSpiBlitMirror:WalkSpiBlit)(a>>16,(u16)a,dst,bytes);
    }
    ProjectileBlit(lo,hi,0);BloodBlit(lo,hi);BannerBlit(lo,hi);
    SpiRamWriteFrom(back,offset,row,n);
}
static void Row(void){
    walk_busy=1;
    /* Own these rows even when clean; animated scenery must never enter here. */
    if(line>=2&&line<=9){
        if(hud_dirty)HudRow();
    }
    else if(line>=10&&line<=14){if(effects_dirty&4)HudRunRow();}
    else if(full||(banner_dirty&&line>=52&&line<76))Span(0,160);
    else{
        u8 *edge=bounds[back-61][0][line-15];
        u8 lo[2]={edge[0],edge[222]},hi[2]={edge[1],edge[223]};
        if(WorldDirty()){lo[0]=0;hi[0]=160;}
        if(effects_dirty&1)ProjectileBounds(&lo[0],&hi[0]);
        if(effects_dirty&2)BloodBounds(&lo[0],&hi[0]);
        if(lo[0]<=hi[1]&&lo[1]<=hi[0])Span(lo[0]<lo[1]?lo[0]:lo[1],hi[0]>hi[1]?hi[0]:hi[1]);
        else{if(hi[0]>lo[0])Span(lo[0],hi[0]);if(hi[1]>lo[1])Span(lo[1],hi[1]);}
    }
    line++;
    walk_busy=0;
}
static void Present(void){
    walk_busy=3;
    BloodPresent();
    memcpy(old_shot_bounds[back-61],shot_bounds,sizeof shot_bounds);
    for(u8 i=0;i<4;i++){old_shot_y[back-61][i]=shot_draw_y[i];old_shot_height[back-61][i]=ShotHeight(i);}
    memcpy(buffer_health[back-61],hud_health,2);
    buffer_round[back-61]=hud_round;buffer_timer[back-61]=draw_timer;
    history_banner[back-61]=draw_banner;history_slide[back-61]=draw_slide;
    mk_banner_shown=draw_banner;mk_slide_shown=draw_slide;
    valid[back-61]=1;buffer_stage[back-61]=stage;
    buffer_camera[back-61]=draw_camera;
    for(u8 i=0;i<2;i++){
        memcpy(bounds[back-61][i],current_bounds[i]+13,222);
        buffer_stamina[back-61][i]=draw_stamina[i]/2;
    }
    u8 old=walk_front;walk_front=back;back=old;
    PauseRows(walk_front);
    memcpy((void *)mk_shown,draw_shown,9);
    mk_stage_shown=stage_pose;buffer_pose[walk_front-61]=stage_pose;
    mk_presentations++;walk_busy=0;
    __asm__ __volatile__(".global mk_presented\nmk_presented:");
}
static u8 TimeForRow(void){
    return sync_phase==0||sync_pulse<=(252-FIRST_RENDER_LINE-WALK_HEIGHT)||sync_pulse>=(252-FIRST_RENDER_LINE+12);
}
#include "pause.inc"
SIZE_TUNED("no-gcse,no-tree-ter") static void Loading(u8 frontend){
    /* FATFS borrows the command cache. Loading uses bounds for SD sectors
     * and a dedicated progress raster, leaving this row tail available. */
    memcpy(row+72,command_velocity,8);
    mk_capture_input=0;
    AudioStop();
    SetRenderingParameters(FIRST_RENDER_LINE,0);
    while(sync_phase!=0);
    memset((void *)mk_load_bitmap,0,20);mk_load_pixel=0;load_fraction=0;
    walk_error=255;
    SetRenderingParameters(FIRST_RENDER_LINE+WALK_HEIGHT/2,1);
    __asm__ __volatile__(".global mk_loading_ready\nmk_loading_ready:" ::: "memory");
    u8 result=Load(frontend);
    if(!result){memset((void *)mk_load_bitmap,255,20);mk_load_pixel=160;WaitVsync(1);}
    while(sync_phase!=0);
    SetRenderingParameters(FIRST_RENDER_LINE,0);walk_error=result;
    memcpy(command_velocity,row+72,8);
    if(walk_error)for(;;)WaitVsync(1);
    memset((void *)mk_load_bitmap,0,20);
}
int main(void){
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){SetUserPostVsyncCallback(CaptureInput);}
#if MK_SKIP_INTRO
    Loading(1);
#else
    walk_error=CommercialPlay();
    if(walk_error){SetRenderingParameters(FIRST_RENDER_LINE,1);for(;;)WaitVsync(1);}
    if(boot_loaded==MK_BOOT_BYTES){mk_audio_loaded=1;Read(0,walk_palette,16);}
    else Loading(1);
    boot_loaded=0;
#endif
frontend:
    mk_capture_input=0;
    BossLeave();
    FrontEnd();mk_ladder_match=0;
nextmatch:
    ShowBattlePlan();
    if(challenger_pending){mk_front_state=3;goto frontend;}
    BuildVersus();BossEnter();Loading(0);ShowVersus();
    if(challenger_pending){Loading(1);mk_front_state=3;goto frontend;}
restartmatch:
    mk_front_state=4;
    mk_round_number=0;mk_round_wins[0]=mk_round_wins[1]=mk_match_done=0;
    mk_banner=mk_banner_slide=0;memset(history_banner,0,sizeof history_banner);memset(history_slide,0,sizeof history_slide);RoundBegin();
    memset(old_shot_bounds,0,sizeof old_shot_bounds);
    memset(valid,0,sizeof valid);memset(buffer_stage,255,sizeof buffer_stage);
    memset(buffer_pose,255,sizeof buffer_pose);
#if MK_NETWORK
    mk_input_raw[0]=mk_input_raw[1]=0;mk_net_step=0;
#endif
    previous[0]=CombatKeys(0);previous[1]=CombatKeys(1);
    InputStart();ConsumeInput();Prepare();render_tick=input_irq_tick;AudioService();AudioClearUnderflows();
    while(line<128){Row();if(!(line&15))AudioService();}Present();render_tick=input_irq_tick;
    while(sync_phase!=0);SetRenderingParameters(FIRST_RENDER_LINE,WALK_HEIGHT);ClearVsyncFlag();walk_ready=1;AudioService();
    u8 pending=1;
    for(;;){
        AudioService();u8 presented=0;
        while(TimeForRow()){
            if(ShakeRows()!=shake_shown)PauseRows(walk_front);
            if(input_queue.tail!=input_queue.head){
#if !MK_NETWORK
                if(!mk_game_mode&&(ReadJoypad(1)&BTN_START)){
                    mk_game_mode=1;challenger_pending=1;Loading(1);mk_front_state=3;goto frontend;
                }

                if(((ReadJoypad(0)&~previous[0])|(ReadJoypad(1)&~previous[1]))&BTN_START){
                    u8 action=Pause();InputStart();
                    if(action){Loading(1);mk_front_state=action==3?3:action==1?2:1;goto frontend;}
                }
                if(!mk_round_state&&(ReadJoypad(0)&~previous[0]&BTN_SELECT)&&!(ReadJoypad(0)&(BTN_SL|BTN_SR|BTN_Y))){if(++mk_stage==MK_WORLD_STAGES)mk_stage=0;}
#endif
                ConsumeInput();
                if(!TimeForRow())break;
            }
            if(pending){
#if MK_NETWORK
                /* A failed link returns to the title; a finished match to selection. */
                /* Close while the fight raster still runs: WaitVsync needs it. */
                if(mk_net_failed){NetworkClose();Loading(1);mk_front_state=1;goto frontend;}
                if(mk_match_done){Loading(1);mk_front_state=2;goto frontend;}
#endif
                if(mk_match_done){
                    if(0){
                        if(++mk_ladder_match<12){Loading(1);BossLeave();goto nextmatch;}
                    }else if(ContinueScreen()){
                        for(u8 i=0;i<2;i++){mk_fighter[i]=mk_roster[i];}
                        BossEnter();goto restartmatch;
                    }
                    Loading(1);mk_front_state=1;goto frontend;
                }
                if(mk_loaded_music!=mk_stage%3||mk_world_loaded!=mk_stage){
                    Loading(2);AudioMusic(mk_stage%3);AudioService();AudioClearUnderflows();InputStart();
                    SetRenderingParameters(FIRST_RENDER_LINE,WALK_HEIGHT);
                }
                Prepare();pending=0;
            }
            else if(line==row_end){
                /* Completed images get at least two raster fields; never
                 * replace one twice in a blank and discard its scanout. */
                if(presented||(u8)(input_irq_tick-render_tick)<2)break;
                Present();render_tick=input_irq_tick;presented=1;pending=1;
            }else{Row();if(!(line&15))AudioService();}
        }
        AudioService();
    }
}

