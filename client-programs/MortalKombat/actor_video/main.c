/* GPL-3.0-or-later. Adapted from SFA2/walk_display/main.c.
 * Restore dirty spans from a clean stage; blend both actors into a back buffer.
 */
#include <uzebox.h>
#include <avr/pgmspace.h>
#include <spiram.h>
#include <petitfatfs/pff.h>
#include "assets.h"
#include "walk_packed.h"
#include "fighter_load_map.h"
#if MK_SFA_BACKGROUND
#include "world_fast_assets.h"
#define WORLD_LAYERS 1
#define WORLD_STRIDE 208
#else
#include "world_assets.h"
#define WORLD_LAYERS 2
#define WORLD_STRIDE 128
#endif
#include "fatality_assets.h"
#include "boss_assets.h"
#include "linear_tables.h"
#include "reptile_assets.h"
#include "boss_timing.h"
#include "throw_victim_assets.h"
#include "fatal_runtime.h"
extern u8 walk_palette[],walk_cache[];
extern volatile u8 sync_phase,sync_pulse;
extern void WalkSpiBlit(u8 bank,u16 address,u8 *dst,u8 bytes);
extern void WalkSpiMask(u8 bank,u16 address,u8 *dst,u8 bytes);
extern void WalkSpiFrozen(u8 bank,u16 address,u8 *dst,u8 bytes);
volatile u8 walk_ready,walk_error,walk_busy,walk_missed,mk_deadline_work;
volatile u8 mk_load_bitmap[20],mk_load_pixel;
static u16 load_fraction;
/* Rollback state (the NET_STATE list) is grouped so that build_actors.py can
   describe it with a few merged ranges. Put nothing else in these sections. */
#define MK_STATE __attribute__((section(".bss.mkstate")))
#define MK_STATE_INIT __attribute__((section(".data.mkstate")))
MK_STATE u8 mk_hold[2],mk_auto;
MK_STATE_INIT u8 mk_x[2]={16,96},mk_fighter[2]={0,6};
volatile u8 mk_stage=1;
MK_STATE u8 mk_roster[2],mk_morph[2];
volatile u8 mk_unlocked;
volatile u8 mk_ladder_match,mk_endurance_leg;
static u8 boss_music_overwritten;
MK_STATE static u8 boss_tick[2];
MK_STATE_INIT static u8 boss_motion[2]={255,255};
static u8 victim_art_loaded=255;
volatile u16 mk_stage_shown;
static u16 stage_pose,buffer_pose[2]={65535,65535},background_tick;
static u8 clock_stage=255,row_end;
static u16 render_field;
static u16 simulation_field;
/* Source animation tables already include the ROM's repeated video fields. */
MK_STATE u16 mk_game_ticks;
MK_STATE_INIT u8 mk_camera=48;
MK_STATE u8 mk_motion[2]; /* 0 idle, 1 backward, 2 forward */
volatile u16 mk_presentations;
volatile u8 mk_shown[9]; /* stage,x0,x1, low pose bytes, flips, fighters; full IDs: mk_pose_shown */
volatile u8 walk_front=61;
u8 walk_scanrows[WALK_HEIGHT*3+3];
#if MK_ASM_SPAN
#define DRAW_LINK
#else
#define DRAW_LINK static
#endif
DRAW_LINK u8 back=62,row[80],line;
static u8 stage;
MK_STATE static u8 x[2],flip[2],fighter[2];
MK_STATE static u16 pose[2];
DRAW_LINK u8 valid[2];
DRAW_LINK u8 current_top,current_bottom;
static u8 buffer_top[2],buffer_bottom[2];
static u8 buffer_stage[2]={255,255},full;
DRAW_LINK u8 bounds[3][2][116][2];
/* Like SFA2, damage is relative to the actual destination buffer. A clean
 * actor still participates when scenery or another actor damages its pixels. */
typedef struct {u32 address;s16 x;u8 y,width,height,ink;} DrawStamp;
DRAW_LINK DrawStamp draw_stamp[3][2];
DRAW_LINK u8 dirty_actor[2];
DRAW_LINK s8 scroll_delta;
static u16 row_address;
#if MK_SFA_BACKGROUND
static u8 direct_rows[2][16];
static u8 overlay_top,overlay_bottom;
#endif
/* 256-pixel rows fit below the frontend caches at byte 16384. */
static u16 SceneOffset(u8 y,u8 camera);
static void __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) Damage(u8 *lo,u8 *hi,s16 l,s16 r){
    if(l<0)l=0;if(r>160)r=160;
    if(l<*lo)*lo=l;if(r>*hi)*hi=r;
}
MK_STATE static u8 subframe[2];
MK_STATE_INIT static u8 direction[2]={0,1};
MK_STATE DRAW_LINK u8 sample[2];
MK_STATE_INIT DRAW_LINK u8 oldfighter[2]={255,255};
MK_STATE DRAW_LINK u8 oldmotion[2];
MK_STATE static u16 previous[2];
static void Read(u32 a,void *dst,u16 n){SpiRamReadInto(a>>16,(u16)a,dst,n);}
/* Tables inside one 64 KiB bank need only 16-bit offsets. The extent check
 * fails the build if repacking ever moves a table across a bank boundary. */
#define TableRead(base,extent,offset,dst,n) do{ \
    _Static_assert(((base)>>16)==(((base)+(extent)-1)>>16),"table crosses SPI bank: " #base); \
    SpiRamReadInto((base)>>16,(u16)(base)+(u16)(offset),dst,n); \
}while(0)
#if MK_NET
#include "network.h"
#endif
#include "audio.inc"
#include "controls.inc"
#include "endurance_assets.h"
static u8 __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) EnduranceMatch(void){return !mk_game_mode&&mk_ladder_match>=7&&mk_ladder_match<=9;}
static u8 __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) EnduranceOpponent(u8 leg){u8 player=mk_roster[0]>=7?mk_roster[0]:mk_fighter[0];return pgm_read_byte(&mk_endurance_opponents[player%7][(mk_ladder_match-7)*2+leg]);}
static void BloodHit(u8 target,u8 flip,u8 heavy,u8 low);
static void BloodStep(void);
static void BloodReset(void);
MK_STATE u8 mk_fatality;
MK_STATE static u8 fatal_pit;
MK_STATE u16 mk_fatal_tick;
static u8 FatalityInput(u8 i,u16 keys,u16 edge);
static void FatalityStep(void);
#include "combat.inc"
#include "presentation_assets.h"
#include "sequence.inc"
static void WorldRow(u8 lo,u8 hi);
#include "hud.inc"
#include "projectiles.inc"
#include "blood.inc"
#include "cpu.inc"
#include "world.inc"
static void PauseRows(u8 bank);
static u8 TimeForRow(void);
#define FATAL_SCENE_SLOT (61UL*65536-16384)
#include "frontend.inc"
#include "commercial.inc"
/* Remap scenery only, before blending actors. No alternate background/cache.
 * Nearest existing RGB332 palette entries to 40% source intensity. */
static void FatalityDarken(u8 n){
    static const u8 map[16] PROGMEM={12,9,9,10,11,11,11,12,12,13,12,13,13,15,15,15};
    for(u8 i=0;i<n;i++){u8 c=row[i];row[i]=(pgm_read_byte(map+(c>>4))<<4)|pgm_read_byte(map+(c&15));}
}
#include "fatality.inc"
#include "bosses.inc"
#if MK_NET
static void Simulation(void);
#include "rollback.inc"
#include "network.inc"
#endif
#if MK_ASSET_BYTES > MK_AUDIO_BASE || MK_FRONT_BYTES > MK_AUDIO_BASE
#error Graphics must not overlap the resident audio bank
#endif
static void LoadProgress(u16 n,u32 step){
    load_fraction+=n;
    while(load_fraction>=step&&mk_load_pixel<160){
        load_fraction-=step;
        mk_load_bitmap[mk_load_pixel/8]|=128>>(mk_load_pixel&7);mk_load_pixel++;
    }
}
#include "loading.inc"
static void __attribute__((noinline)) Simulation(void){
    RoundStep();
    mk_game_ticks++;
    if(mk_fatality>=2)goto simulated;
    BossControls();
    CpuStep();
    u16 keys[2]={CombatKeys(0),CombatKeys(1)};
    u16 edge=keys[0]&~previous[0];
    if((keys[0]&BTN_SELECT)&&(edge&BTN_SR))mk_auto^=1;
    for(u8 i=0;i<2;i++)MotionInput(i,keys[i]);
    for(u8 i=0;i<2;i++)MovementInput(i,keys[i]);
    for(u8 i=0;i<2;i++)CombatInput(i,keys[i]&~previous[i]);
    MechanicsStep();CombatContacts();
    if((keys[0]&BTN_SELECT)&&(edge&BTN_SL))mk_hold[0]^=1;
    if((keys[0]&BTN_SELECT)&&(edge&BTN_Y))mk_hold[1]^=1;
    s8 movement[2]={0,0};u8 left_player=mk_x[0]>mk_x[1]?1:0;
    for(u8 i=0;i<2;i++){
        previous[i]=keys[i];
        if((!CanControl(i)&&!(i&&mk_endurance_entering)&&mk_stance[i]!=4)||(mk_action[i]&&!AirAttack(i))){
            /* Attack/reaction locks movement until native recovery completes. */
        }else if(mk_stance[i]){
            if(mk_stance[i]==4){
                /* Contact clears this sample's horizontal movement flag. */
                if(movement_current[i].height&128)MoveFraction(i,jump_dx[i]);
            }
        }else if(mk_auto){
            if(mk_x[i]>=112)direction[i]=1;
            if(mk_x[i]==0)direction[i]=0;
            movement[i]=direction[i]?-1:1;
            if((mk_presentations%(i?3:2))==0){
                mk_x[i]+=direction[i]?-1:1;
            }
        }else{
            if(keys[i]&BTN_LEFT){WalkMove(i,-1);movement[i]=-1;}
            else if(keys[i]&BTN_RIGHT){WalkMove(i,1);movement[i]=1;}
        }
        fighter[i]=mk_fighter[i]%MK_FIGHTERS;
    }
    GroundSeparation(left_player);CameraStep();for(u8 i=0;i<2;i++)x[i]=mk_x[i]&~1;
    flip[0]=x[0]>x[1];flip[1]=!flip[0];
    for(u8 i=0;i<2;i++){
        if(mk_timeout&&mk_round_state&&i!=mk_round_winner){pose[i]=DizzyPose(i);mk_ending_done[i]=1;mk_motion[i]=12;continue;}
        if(mk_round_state==5&&i!=mk_round_winner){flip[i]=attack_facing[i];pose[i]=DizzyPose(i);mk_motion[i]=12;continue;}
        if(mk_action[i]==ACT_FALL&&mk_skill_step[i]){flip[i]=attack_facing[i];pose[i]=SkillPose(i);mk_motion[i]=20;continue;}
        if((mk_round_state==1||mk_round_state==2||mk_round_state==6||mk_round_state==7||mk_round_state==9||mk_round_state==11)&&(mk_damage[i]>=100||(mk_round_state!=1&&mk_round_state!=9&&mk_round_state!=11))){
            flip[i]=attack_facing[i];pose[i]=EndingPose(i);mk_motion[i]=mk_damage[i]>=100?6:7;continue;
        }
        if(ThrowPose(i)||BossActionPose(i))continue;
        if(mk_action[i]>=ACT_FALL){
            if(AirAttack(i))MovementPose(i);
            flip[i]=attack_facing[i];pose[i]=SkillPose(i);mk_motion[i]=16+mk_action[i];continue;
        }
        if((CanControl(i)||(i&&mk_endurance_entering)||mk_stance[i]==4)&&mk_stance[i]){if(mk_stance[i]==4)flip[i]=attack_facing[i];pose[i]=MovementPose(i);mk_motion[i]=7+mk_stance[i];continue;}
        if(mk_action[i]){
            u8 action=mk_action[i]-1,tick=mk_action_tick[i];flip[i]=attack_facing[i];
            if(mk_action[i]<=2){pose[i]=StrikePose(i);mk_motion[i]=action+3;continue;}
            /* Native Goro: ten fields of hit, then guard until field 32. */
            u8 kind=mk_skill_step[i],fields=32;
            if(mk_roster[i]==7)tick=0;
            else{
                fields=!kind?15:kind==1?17:pgm_read_byte(&mk_hit_fields[fighter[i]]);
                if(kind)MoveFraction(i,mk_x[i]<mk_x[1-i]?-10:10);
                tick=(u16)tick*pgm_read_byte(&mk_combat_lengths[fighter[i]][2])/fields;
            }
            pose[i]=HitPose(fighter[i],tick);
            if(++mk_action_tick[i]>=fields){
                if(mk_round_state&&mk_damage[i]>=100)mk_action_tick[i]--;
                else mk_action[i]=0;
            }
            sample[i]=subframe[i]=0;oldmotion[i]=255;mk_motion[i]=action+3;
            continue;
        }
        u8 action=movement[i]?(((movement[i]<0)==flip[i])?2:1):0;
        mk_motion[i]=action;
        if(fighter[i]!=oldfighter[i]||action!=oldmotion[i]){
            sample[i]=0;subframe[i]=0;oldfighter[i]=fighter[i];oldmotion[i]=action;
        }
        pose[i]=action?WalkPose(fighter[i],action-1,sample[i]):IdlePose(fighter[i],sample[i]);
        if(!mk_hold[i]&&++subframe[i]==(action?1:2)){
            subframe[i]=0;
            if(++sample[i]==(action?62:pgm_read_byte(&mk_lengths[fighter[i]])))sample[i]=0;
        }
    }
simulated:
    __asm__ __volatile__(".global mk_simulated\nmk_simulated:" ::: "memory");
 }
static void __attribute__((noinline)) Advance(void){
    walk_busy=0;render_field=ClockField();
    u16 elapsed=render_field-simulation_field;simulation_field=render_field;
    if(elapsed>6&&mk_fatality<2)elapsed=1;
    for(u8 tick=0;tick<elapsed;tick++){
#if MK_NET
        if(mk_net_active){
            if(!NetworkAdvance())break;
            if(mk_fatality==1){walk_error=FatalityLoad();mk_fatality=2;mk_fatal_tick=0;}
            if(mk_match_done)break;
            continue;
        }
#endif
        Simulation();
    }
}
static MkCombatPose descriptor_cache[2];
static u16 descriptor_id[2]={65535,65535};
#if MK_ASM_SPAN
extern void ClearBounds(void *edges,u8 rows);
extern void CopyBounds(void *dst,const void *src,u8 blocks);
#else
static void ClearBounds(void *edges,u8 rows){memset(edges,0,(u16)rows*2);}
static void CopyBounds(void *dst,const void *src,u8 blocks){memcpy(dst,src,(u16)blocks*8);}
#endif
static void Prepare(void){
    WorldPrepare();scroll_delta=(s16)buffer_camera[back-61]-mk_camera;if(!mk_fatality)AudioMusic(stage%3);
    if(mk_fatality>=2)FatalityPrepare();
    /* Simulation may span a video interrupt; reserve fresh bus time for bounds. */
    while(sync_phase!=0&&sync_pulse>252-FIRST_RENDER_LINE-WALK_HEIGHT&&sync_pulse<252-FIRST_RENDER_LINE+24);
    walk_busy=2;
    for(u8 i=0;i<2;i++){
        DrawStamp *d=&draw_stamp[2][i];u32 edges;
        d->width=48;d->height=80;d->x=x[i];d->y=38;
        d->ink=(mk_action[i]==ACT_FROZEN)|(mk_roster[i]==9?2:0);
        dirty_actor[i]=1;
        if((mk_fatality>=2&&!PitWinner(i))||(d->ink&4)){ClearBounds(bounds[2][i],116);continue;}
        if(i&&mk_endurance_entering)d->x=(mk_entrance_x>>4)&~1;
        if(mk_action[i]==ACT_RUSH&&mk_fighter[i]==6)d->x=(teleport_x[i]>>4)&~1;
        MkCombatPose special;u8 is_boss=ThrowVictimPose(i,&special)||BossPose(i,&special);
        if(i&&mk_round_state==10){memcpy_P(&special,&mk_flame_poses[mk_round_tick/10],sizeof special);is_boss=1;}
        if(!is_boss&&pose[i]<MK_COMBAT_BASE){
            d->address=MK_POSE_OFFSET+((u32)pose[i]*2+flip[i])*MK_POSE_BYTES;
            edges=MK_BOUNDS_OFFSET+((u16)pose[i]*2+flip[i])*160UL;
        }else{
            MkCombatPose p;if(is_boss)p=special;else{
                if(descriptor_id[i]!=pose[i]){
                    Read(MK_POSE_DIRECTORY+(u16)(pose[i]-MK_COMBAT_BASE)*sizeof p,&descriptor_cache[i],sizeof p);
                    descriptor_id[i]=pose[i];
                }
                p=descriptor_cache[i];
            }
            d->height=p.height;d->width=p.width;d->x+=(flip[i]?48-p.width-p.x:p.x);
            d->y=38+p.y;d->address=p.offset+(u16)flip[i]*(p.width/2)*p.height;
            edges=p.offset+(u16)p.width*p.height+(u16)flip[i]*p.height*2;
        }
        if(mk_roster[i]==9&&!is_boss){
            u32 cached;Read(MK_REPTILE_DIRECTORY+(u16)pose[i]*4UL,&cached,4);
            if(cached)d->address=cached+(u16)flip[i]*(d->width/2)*d->height;
        }
        mk_draw_air[i]=0;
        if(mk_launch_height[i]||((mk_stance[i]==4||is_boss||mk_action[i]==ACT_RUSH)&&(mk_motion[i]>=16||is_boss||(mk_stance[i]==4&&MovementAction(i)>=4))&&mk_jump_height[i])){
            u8 h=mk_launch_height[i]?mk_launch_height[i]:mk_jump_height[i];if(h>d->y-2)h=d->y-2;
            d->y-=h;mk_draw_air[i]=h;
        }
        dirty_actor[i]=scroll_delta||mk_fatality||!valid[back-61]||memcmp(d,&draw_stamp[back-61][i],sizeof(*d));
        if(!dirty_actor[i]){CopyBounds(bounds[2][i],bounds[back-61][i],29);continue;}
        /* Status rows never contain actors; omit their bounds in all three
           histories, saving 96 SRAM bytes and the corresponding SPI copies. */
        u8 top=d->y<10?10:d->y,bottom=d->y+d->height;if(bottom>126)bottom=126;
        if(bottom<=top){ClearBounds(bounds[2][i],116);continue;}
        /* The SPI read replaces every byte inside the sprite interval.
         * Clear only the rows outside it, not data about to be overwritten. */
        ClearBounds(bounds[2][i],top-10);
        ClearBounds(bounds[2][i]+bottom-10,126-bottom);
        Read(edges+(u16)(top-d->y)*2,bounds[2][i]+top-10,(u16)(bottom-top)*2);
#if MK_ASM_SPAN
        extern void ClipBounds(u8 *edges,s16 x,u8 count);
        ClipBounds(bounds[2][i][top-10],d->x,bottom-top);
#else
        for(u8 y=top;y<bottom;y++){
            u8 *b=bounds[2][i][y-10];if(b[0]==b[1])continue;
            s16 lo=d->x+b[0],hi=d->x+b[1];
            lo=lo<0?0:lo>160?160:lo;hi=hi<0?0:hi>160?160:hi;
            b[0]=lo;b[1]=hi;
        }
#endif
    }
    full=mk_fatality==2||buffer_stage[back-61]!=stage;
    /* Camera motion does not change the dedicated opaque HUD. */
    hud_dirty=mk_fatality==2||buffer_stage[back-61]!=stage;
    hud_round=mk_round_wins[0]|(mk_round_wins[1]<<2);
    BannerPrepare();ProjectilePrepare();
    blood_damage=mk_blood_age[0]|mk_blood_age[1]|blood_old_active[back-61][0]|blood_old_active[back-61][1];
#if MK_SFA_BACKGROUND
    overlay_top=128;overlay_bottom=0;
    if(mk_banner)Damage(&overlay_top,&overlay_bottom,52,76);
    if(mk_projectile[0]|mk_projectile[1])Damage(&overlay_top,&overlay_bottom,62,86);
    for(u8 i=0;i<2;i++)if(mk_blood_age[i])Damage(&overlay_top,&overlay_bottom,mk_blood_y[i],(s16)mk_blood_y[i]+(mk_blood_heavy[i]?62:43));
#endif
    if(scroll_delta&&(mk_banner||history_banner[back-61]))banner_dirty=1;
    if(buffer_round[back-61]!=hud_round||buffer_timer[back-61]!=mk_timer)hud_dirty=1;
    for(u8 i=0;i<2;i++){
        hud_health[i]=mk_damage[i]>=100?0:100-mk_damage[i];
        if(buffer_health[back-61][i]!=hud_health[i])hud_dirty=1;
    }
#if MK_ASM_SPAN
    /* SFA2's tight vertical damage interval. Empty rows already scan directly
     * from scenery; only current and previous occupied rows need decisions. */
    extern void ActorRange(void);ActorRange();
    if(overlay_top<current_top)current_top=overlay_top;
    if(overlay_bottom>current_bottom)current_bottom=overlay_bottom;
    line=current_top<buffer_top[back-61]?current_top:buffer_top[back-61];
    row_end=current_bottom>buffer_bottom[back-61]?current_bottom:buffer_bottom[back-61];
    if(full){line=0;row_end=128;}
    if(hud_dirty){if(line>2)line=2;if(row_end<10)row_end=10;}
    if(line>row_end)line=row_end;
#else
    line=(full||scroll_delta)?0:2;row_end=(full||scroll_delta)?128:126;
    if(hud_dirty&&line>2)line=2;
#endif
    walk_busy=0;
}
#if MK_ASM_SPAN
typedef char DrawStampAssemblyABI[sizeof(DrawStamp)==10?1:-1];
extern void Span(u8 lo,u8 hi);
void __attribute__((noinline,used,externally_visible)) SpanBackground(u8 lo,u8 hi){
    u8 n=(u8)(hi-lo)>>1;
    if(mk_fatality>=2&&fatal_pit)FatalityBlit(lo,hi);
    else if(mk_fatality>=2)Read(FATAL_SCENE_SLOT+(u16)line*80+lo/2,row,n);
    else WorldRow(lo,hi);
}
void __attribute__((noinline,used,externally_visible)) SpanEffects(u8 lo,u8 hi){
#else
static void Span(u8 lo,u8 hi){
    u8 n=(u8)(hi-lo)>>1;u16 offset=row_address+lo/2;
    if(mk_fatality>=2&&fatal_pit)FatalityBlit(lo,hi);
    else if(mk_fatality>=2)Read(FATAL_SCENE_SLOT+(u16)line*80+lo/2,row,n);
    else WorldRow(lo,hi);
    if(line>=10&&line<126)for(u8 i=0;i<2;i++){
        u8 *edge=bounds[2][i][line-10];
        if(edge[0]==edge[1])continue;
        u8 left=edge[0]>lo?edge[0]:lo,right=edge[1]<hi?edge[1]:hi;
        if(right<=left)continue;
        u32 a=draw_stamp[2][i].address+(u16)(u8)(line-draw_stamp[2][i].y)*(draw_stamp[2][i].width/2)+((u8)(left-draw_stamp[2][i].x)>>1);
        u8 *dst=row+((u8)(left-lo)>>1),bytes=(u8)(right-left)>>1;
        if(mk_action[i]==ACT_FROZEN)WalkSpiFrozen(a>>16,(u16)a,dst,bytes);
        else WalkSpiBlit(a>>16,(u16)a,dst,bytes);
    }
#endif
    if(mk_fatality>=2&&!fatal_pit)FatalityBlit(lo,hi);
    if(mk_projectile[0]|mk_projectile[1])ProjectileBlit(lo,hi);
    if(mk_blood_age[0]|mk_blood_age[1])BloodBlit(lo,hi);
    if(mk_banner)BannerBlit(lo,hi);
#if MK_ASM_SPAN
    SpiRamWriteFrom(back,row_address+lo/2,row,(u8)(hi-lo)>>1);
#else
    SpiRamWriteFrom(back,offset,row,n);
#endif
}
/* Camera motion dirties every actor, and effect bounds cover their current
 * pixels. They are drawn below; exposed edges need only clean scenery here. */
static void __attribute__((always_inline)) Expose(u8 lo,u8 hi){
    WorldRow(lo,hi);
    SpiRamWriteFrom(back,row_address+lo/2,row,(u8)(hi-lo)>>1);
}
#if MK_ASM_SPAN
extern void RowDamage(void);
/* Effect bounds are rare; keep their address-taken bounds out of RowOverlay's frame. */
static u16 __attribute__((noinline)) EffectBounds(u8 lo,u8 hi){
    ProjectileBounds(&lo,&hi);BloodBounds(&lo,&hi);return lo|(u16)hi<<8;
}
void __attribute__((noinline,used,externally_visible)) RowOverlay(u8 lo0,u8 hi0,u8 lo1,u8 hi1){
    if(shot_damage|blood_damage){u16 b=EffectBounds(lo0,hi0);lo0=b;hi0=b>>8;}
    /* Bounds are 0..160 pixels. One wider transfer is cheaper than two
     * SPI transactions across a small gap; the additions fit in one byte. */
    if(lo0<=(u8)(hi1+8)&&lo1<=(u8)(hi0+8))Span(lo0<lo1?lo0:lo1,hi0>hi1?hi0:hi1);
    else{if(hi0>lo0)Span(lo0,hi0);if(hi1>lo1)Span(lo1,hi1);}
}
#endif
static void Row(void){
    walk_busy=1;
#if MK_SFA_BACKGROUND
    /* Avoid variable-shift and multiply loops on every row. */
    static const u8 row_bits[8]={1,2,4,8,16,32,64,128};
    u8 bit=row_bits[line&7],*direct=(back==61?direct_rows[0]:direct_rows[1])+(line>>3),was_direct=*direct&bit;
    *direct&=~bit;
    if((line<2||line>9)&&!mk_fatality&&!(line>=overlay_top&&line<overlay_bottom)&&
       (line<10||line>=126||(bounds[2][0][line-10][0]==bounds[2][0][line-10][1]&&bounds[2][1][line-10][0]==bounds[2][1][line-10][1]))){
        *direct|=bit;line++;walk_busy=0;return;
    }
#else
    u8 was_direct=0;
#endif
    row_address=SceneOffset(line,mk_camera);
    scroll_delta=(buffer_camera[back-61]==mk_camera||(line>=2&&line<=9))?0:world_delta[SceneRate(line)];
    /* Own these rows even when clean; animated scenery must never enter here. */
    if(!(mk_fatality&&fatal_pit)&&line>=2&&line<=9){
        if(hud_dirty)HudRow();
    }
    else if(full||was_direct||WorldDirty()||(banner_dirty&&line>=52&&line<76))Span(0,160);
    else{
        /* Repair newly exposed pixels; old offscreen contents are not trusted. */
        if(scroll_delta>0)Expose(0,scroll_delta);
        else if(scroll_delta<0)Expose(160+scroll_delta,160);
#if MK_ASM_SPAN
        RowDamage();
#else
        u8 lo[2],hi[2];
        for(u8 i=0;i<2;i++){
            lo[i]=160;hi[i]=0;
            if(line<10||line>=126||!dirty_actor[i])continue;
            u8 *edge=bounds[2][i][line-10];
            if(edge[0]!=edge[1]){lo[i]=edge[0];hi[i]=edge[1];}
            if(valid[back-61]){
                edge=bounds[back-61][i][line-10];
                if(edge[0]!=edge[1]){
                    Damage(&lo[i],&hi[i],(s16)edge[0]+scroll_delta,(s16)edge[1]+scroll_delta);
                }
            }
        }
        ProjectileBounds(&lo[0],&hi[0]);
        BloodBounds(&lo[0],&hi[0]);
        if(lo[0]<=hi[1]+8&&lo[1]<=hi[0]+8)Span(lo[0]<lo[1]?lo[0]:lo[1],hi[0]>hi[1]?hi[0]:hi[1]);
        else{if(hi[0]>lo[0])Span(lo[0],hi[0]);if(hi[1]>lo[1])Span(lo[1],hi[1]);}
#endif
    }
    line++;
    walk_busy=0;
}
static void Present(void){
    /* Publishing direct scenery addresses costs more than one drawing row. */
    while(sync_phase!=0&&sync_pulse>252-FIRST_RENDER_LINE-WALK_HEIGHT&&sync_pulse<252-FIRST_RENDER_LINE+20);
    walk_busy=3;
    BloodPresent();
    memcpy(old_shot_bounds[back-61],shot_bounds,4);
    for(u8 i=0;i<2;i++)old_shot_y[back-61][i]=ShotTop(mk_projectile[i]);
    memcpy(buffer_health[back-61],hud_health,2);
    buffer_round[back-61]=hud_round;buffer_timer[back-61]=mk_timer;
    history_banner[back-61]=mk_banner;history_slide[back-61]=mk_banner_slide;
    mk_banner_shown=mk_banner;mk_slide_shown=mk_banner_slide;
    memcpy(draw_stamp[back-61],draw_stamp[2],sizeof draw_stamp[2]);
    valid[back-61]=1;buffer_stage[back-61]=stage;
    buffer_top[back-61]=current_top;buffer_bottom[back-61]=current_bottom;
    buffer_camera[back-61]=mk_camera;buffer_world_cloud[back-61]=world_cloud;
    CopyBounds(bounds[back-61],bounds[2],58);
    u8 old=walk_front;walk_front=back;back=old;
    PauseRows(walk_front);
    mk_shown[0]=stage;
    mk_stage_shown=stage_pose;buffer_pose[walk_front-61]=stage_pose;
    for(u8 i=0;i<2;i++){mk_shown[1+i]=x[i];mk_shown[3+i]=pose[i];mk_shown[5+i]=flip[i];mk_shown[7+i]=fighter[i];}
    mk_presentations++;walk_busy=0;
    mk_pose_shown[0]=pose[0];mk_pose_shown[1]=pose[1];
    __asm__ __volatile__(".global mk_presented\nmk_presented:" ::: "memory");
}
static u8 TimeForRow(void){
    return sync_phase==0||sync_pulse<=(252-FIRST_RENDER_LINE-WALK_HEIGHT)||sync_pulse>=(252-FIRST_RENDER_LINE+12);
}
#include "pause.inc"
static void Loading(u8 frontend){
    AudioStop();
    SetRenderingParameters(FIRST_RENDER_LINE,0);
    while(sync_phase!=0);
    memset((void *)mk_load_bitmap,0,20);mk_load_pixel=0;load_fraction=0;
    walk_error=255;
    SetRenderingParameters(FIRST_RENDER_LINE+WALK_HEIGHT/2,1);
    __asm__ __volatile__(".global mk_loading_ready\nmk_loading_ready:" ::: "memory");
    /* Accelerate blocking asset I/O only; restore pacing even on load failure. */
    EmulatorHint(EMU_HINT_SPEED,1);
    /* The loading screen draws no actors: lend their bounds to the disk
     * reader as a data sector and a FAT/directory sector cache. */
    disk_cache=(u8 *)bounds+512;disk_cache_lba=~0UL;
    u8 result=Load(frontend);
    disk_cache=0;valid[0]=valid[1]=0;
    __asm__ __volatile__(".global mk_assets_loaded\nmk_assets_loaded:" ::: "memory");
    EmulatorHint(EMU_HINT_SPEED,0);
    if(!result){memset((void *)mk_load_bitmap,255,20);mk_load_pixel=160;WaitVsync(1);}
    while(sync_phase!=0);
    SetRenderingParameters(FIRST_RENDER_LINE,0);walk_error=result;
    if(walk_error)for(;;)WaitVsync(1);
}
int main(void){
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
    mk_fatality=0;
    BossLeave();
    FrontEnd();mk_ladder_match=0;Loading(3);
#if MK_NET
    __asm__ __volatile__(".global mk_network_play\nmk_network_play:" ::: "memory");
    if(mk_net_requested)mk_net_active=1;
#endif
nextmatch:
    mk_fatality=0;ShowBattlePlan();
    if(challenger_pending){Loading(1);mk_front_state=3;goto frontend;}
    BuildVersus();BossEnter();Loading(0);ShowVersus();
    if(challenger_pending){Loading(1);mk_front_state=3;goto frontend;}
restartmatch:
    mk_fatality=0;mk_front_state=4;
    mk_round_number=0;mk_round_wins[0]=mk_round_wins[1]=mk_match_done=0;
    mk_banner=mk_banner_slide=0;memset(history_banner,0,sizeof history_banner);memset(history_slide,0,sizeof history_slide);RoundBegin();
    memset(old_shot_bounds,0,sizeof old_shot_bounds);
    memset(valid,0,sizeof valid);memset(buffer_stage,255,sizeof buffer_stage);
    memset(buffer_pose,255,sizeof buffer_pose);clock_stage=255;
    previous[0]=CombatKeys(0);previous[1]=CombatKeys(1);
    Advance();Prepare();AudioService();AudioClearUnderflows();
    /* Online rematches retain live scanout while reusing resident assets. */
    while(line<128){if(TimeForRow())Row();AudioService();}Present();
    while(sync_phase!=0);SetRenderingParameters(FIRST_RENDER_LINE,WALK_HEIGHT);ClearVsyncFlag();walk_ready=1;AudioService();
    u8 pending=1;
    for(;;){
        AudioService();u8 presented=0;
        while(TimeForRow()){
            if(pending){
                if((u16)(ClockField()-render_field)<1)break;
                if(!mk_game_mode&&(ReadJoypad(1)&BTN_START)){
                    mk_game_mode=1;challenger_pending=1;Loading(1);mk_front_state=3;goto frontend;
                }
                #if MK_NET
                if(mk_net_failed){NetworkClose();Loading(1);mk_front_state=1;goto frontend;}
                if(mk_net_active&&mk_match_done)goto restartmatch;
#endif
                if(mk_match_done){
                    /* Finish the scene without the departing interlaced banner
                       before adding continue/completion text. No asset reload. */
                    Prepare();mk_banner=0;full=1;line=0;row_end=128;
                    while(line<128){if(TimeForRow())Row();AudioService();}Present();
                    if(!mk_game_mode&&mk_round_winner==0){
                        if(++mk_ladder_match<12){BossLeave();goto nextmatch;}
                        CampaignComplete();
                    }else if(ContinueScreen()){
                        for(u8 i=0;i<2;i++){mk_fighter[i]=mk_roster[i];}
                        BossEnter();goto restartmatch;
                    }
                    Loading(1);mk_front_state=1;goto frontend;
                }
                if(mk_fatality==1){
                    walk_error=FatalityLoad();if(walk_error)for(;;)WaitVsync(1);
                    mk_fatality=2;mk_fatal_tick=0;simulation_field=ClockField();
                }
                /* Preparing variable-width bounds is heavier than one span.
                 * Reserve enough blanking time before entering it. */
                if(sync_phase!=0&&sync_pulse>252-FIRST_RENDER_LINE-WALK_HEIGHT&&sync_pulse<252-FIRST_RENDER_LINE+24)break;
                if(
#if MK_NET
                   !mk_net_active&&
#endif
                   ((ReadJoypad(0)&~previous[0])|(ReadJoypad(1)&~previous[1]))&BTN_START){
                    u8 action=Pause();clock_field=simulation_field=ClockField();
                    if(action){Loading(1);mk_front_state=action==3?3:action==1?2:1;goto frontend;}
                }
                if(
#if MK_NET
                   !mk_net_active&&
#endif
                   !mk_round_state&&(ReadJoypad(0)&~previous[0]&BTN_SELECT)&&!(ReadJoypad(0)&(BTN_SL|BTN_SR|BTN_Y)))mk_stage=(mk_stage+1)%MK_WORLD_STAGES;
                if(!mk_fatality&&(mk_loaded_music!=mk_stage%3||mk_world_loaded!=mk_stage)){
                    Loading(2);AudioMusic(mk_stage%3);AudioService();AudioClearUnderflows();
                    SetRenderingParameters(FIRST_RENDER_LINE,WALK_HEIGHT);
                }
                Advance();Prepare();pending=0;
            }
            else if(line==row_end){
                if(presented)break;
                Present();presented=1;pending=1;
            }else{Row();if(!(line&15))AudioService();}
        }
        AudioService();
    }
}

