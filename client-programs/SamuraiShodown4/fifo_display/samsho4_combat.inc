/* Arcade normal clips. SPI holds the frame stream, and
 * each fighter retains its current record across repeated animation fields. */
typedef struct {uint8_t height;int8_t dx;} Ss4JumpPoint;
typedef struct {uint8_t cast,spawn,speed,life,reaction,landing;int8_t box[4];} Ss4Tornado;
typedef struct {uint8_t clip,raw[6],pause[6],reaction[6],fall,overhead;uint16_t teleport_distance;} Ss4Special;
/* Raw damage is below 128; its high bit carries the normal's knockdown flag. */
typedef struct {uint8_t raw,pause,hit,guard,rebound,guard_pause;} Ss4Impact;
typedef struct {Ss4Special action;uint8_t flags;} Ss4ComboProfile;
typedef struct {uint8_t raw,pause,guard_pause,fall,reaction;} Ss4BareImpact;
typedef struct {uint32_t attack,hurt;uint8_t counter,kind,raw;} Ss4BoxType;
typedef struct {
    uint16_t clip_base;
    uint8_t near_distance,air_heavy_raw,offense,defense,rage_bonus,rage_gain;
    uint16_t rage_duration;
    uint32_t jump_offset[3];
    uint8_t jump_length[3];
} Ss4Profile;
/* Special moves beyond the direct chains ("arts"). Offsets index the owner's
 * path blob; travel is in half pixels along the caster's facing. */
typedef struct {uint16_t clip,contact,track,track_length,blow;int16_t warp;uint8_t shot,spawn,flags,grab_at,range,limit;} Ss4Art;
typedef struct {uint8_t raw,pause,kind;} Ss4Blow;
typedef struct {uint16_t path,boxes,blow;uint8_t length,impact,hits;} Ss4Shot;
#include "samsho4_combat_data.h"
#include "samsho4_cpu_recovery.h"
#include "samsho4_frontend_tables.h"
#if __has_include("samsho4_reactions.h")
#include "samsho4_reactions.h"
#endif
#include "samsho4_combat_offset.h"
#include "samsho4_sound.h"
/* Stored headers share collision lists; keep the cached/checksummed ABI unchanged. */
typedef char Ss4StoredFrameFits[SS4_FRAME_BYTES<=sizeof(Ss4Frame)?1:-1];
#ifdef __AVR__
#include "bus.h"
#ifdef SS4_METADATA_OFFSET
#include "samsho4_metadata.h"
/* Borrow disposable composition bytes; no stack array or persistent SRAM. */
extern uint8_t walk_cache[];
static uint8_t Ss4MetaByte(uint16_t address){
    AudioRead(SS4_METADATA_OFFSET+address,walk_cache+240,1);return walk_cache[240];
}
static uint16_t Ss4MetaWord(uint16_t address){
    AudioRead(SS4_METADATA_OFFSET+address,walk_cache+240,2);return *(uint16_t *)(walk_cache+240);
}
static uint32_t Ss4MetaLong(uint16_t address){
    AudioRead(SS4_METADATA_OFFSET+address,walk_cache+240,4);return *(uint32_t *)(walk_cache+240);
}
#undef BYTE
#undef WORD
#define BYTE(x) Ss4MetaByte((uint16_t)&(x))
#define WORD(x) Ss4MetaWord((uint16_t)&(x))
#define SS4_DWORD(x) Ss4MetaLong((uint16_t)&(x))
#endif
#endif
/* C routines that ss4_asm.S calls are external on the console. */
#if defined(__AVR__) && SS4_ASM
#define SS4_SHARED
#else
#define SS4_SHARED static
#endif
#ifdef __AVR__
static uint8_t Ss4TableByte(const uint8_t *p){return pgm_read_byte(p);}
#else
static uint8_t Ss4TableByte(const uint8_t *p){return *p;}
#endif

#ifndef SS4_DWORD
#ifdef __AVR__
#define SS4_DWORD(x) pgm_read_dword(&(x))
#else
#define SS4_DWORD(x) (x)
#endif
#endif
static uint32_t Ss4Bank(Ss4Playback *p);
#ifdef SS4_WEAPON_COUNT
static void Ss4WeaponFrame(uint8_t i);
static uint16_t Ss4WeaponPosition(uint8_t i);
static uint8_t Ss4WeaponRead(uint8_t i,uint8_t *entry);
static int16_t Ss4WeaponX(uint8_t i,uint8_t *entry);
SS4_SHARED uint32_t Ss4Type(uint8_t type,uint8_t hurt);
SS4_SHARED uint8_t Ss4Height(uint8_t i);
#if defined(__AVR__) && SS4_ASM
uint8_t Ss4Overlap(const Ss4Box *a,const Ss4Box *b,int16_t dx,int16_t dy,uint8_t faces); /* ss4_asm.S */
#else
static uint8_t Ss4Overlap(const Ss4Box *a,const Ss4Box *b,int16_t dx,int16_t dy,uint8_t faces);
#endif
#endif
#ifdef SS4_ART_BASE
static uint8_t Ss4ShotEffect(uint8_t lane,Ss4OriginalEffect *out);
#ifdef SS4_FLAME_ART
static void Ss4FlameEffect(uint8_t lane,Ss4OriginalEffect *out);
#endif
static void Ss4ArtWarp(uint8_t i);
#endif
static void Ss4EffectCopy(Ss4OriginalEffect *out,const Ss4Box *box){
    const uint8_t *p=(const uint8_t *)box;
    out->pose=p[0]|((uint16_t)p[1]<<8);out->dx=(int8_t)p[2];out->dy=(int8_t)p[3];
}

SS4_SHARED void Ss4Visual(uint8_t i,uint8_t kind,int16_t x,int8_t top,uint8_t face){
    game.visual_effect[i]=(Ss4VisualEffect){Clamp(x),top,36+8*kind+face,8};
}
Ss4OriginalEffect GameOriginalEffect(uint8_t lane){
    Ss4OriginalEffect result={65535,0,0,lane};
    const Ss4VisualEffect *visual=game.visual_effect+lane;
    if(visual->life&&visual->frame==SS4_HEAL_FX_TAG){
        uint32_t address=Ss4Bank(ss4+lane)+SS4_DWORD(ss4_heal_fx_offset[FighterIdentity(lane)])+
            (uint16_t)(SS4_HEAL_FX_FIELDS-visual->life)*6;
#ifdef __AVR__
        extern uint8_t walk_cache[];
        uint8_t *entry=walk_cache+240;
        AudioRead(address,entry,6);
#else
        const uint8_t *entry=ss4_frame_data+address;
#endif
        uint8_t face=game.fighter[lane].face;
        result.pose=entry[face*2]|((uint16_t)entry[face*2+1]<<8);
        int16_t dx=(int8_t)entry[4]+visual->x-game.fighter[lane].x;
        result.dx=face?-dx:dx;result.dy=(int8_t)entry[5];return result;
    }
#ifdef SS4_ART_BASE
    if(game.projectile[lane].active>1&&Ss4ShotEffect(lane,&result))return result;
#endif
    uint8_t owner=lane^1;
    if(game.fighter[owner].state==G_KO&&(ss4[owner].frame.count&32)){
        Ss4EffectCopy(&result,ss4[owner].frame.box+6);result.owner=owner;
        if(result.pose!=65535)return result;
    }
    if(ss4[lane].frame.count&32){Ss4EffectCopy(&result,ss4[lane].frame.box+5);result.owner=lane;}
#ifdef SS4_WEAPON_COUNT
    if(result.pose==65535){
#ifdef __AVR__
        uint8_t *entry=walk_cache+240;
#else
        uint8_t buffer[7],*entry=buffer;
#endif
        int16_t x=Ss4WeaponX(lane,entry);
        if(x!=0x7fff){
            uint8_t flags=game.dizzy_threshold[lane];
            int16_t dx;
            result.pose=entry[0]|((uint16_t)entry[1]<<8);
            dx=(x/2)-game.fighter[lane].x+(flags&8?-(int8_t)entry[4]:(int8_t)entry[4]);
            result.dx=flags&8?-dx:dx;result.dy=(int8_t)entry[5];
            result.owner=lane|128|((flags&8)?64:0);
        }
    }
#endif
#ifdef SS4_FLAME_ART
    if(result.pose==65535)Ss4FlameEffect(lane,&result);
#endif
    return result;
}

static __attribute__((noinline)) uint32_t Ss4Bank(Ss4Playback *p){
#ifdef __AVR__
    return SS4_COMBAT_OFFSET+(p==ss4+1?SS4_COMBAT_STRIDE:0);
#else
    return ss4_bank_starts[FighterIdentity(p==ss4+1)];
#endif
}
#if defined(__AVR__) && SS4_ASM
void Ss4Load(Ss4Playback *p); /* ss4_asm.S */
#else
static void Ss4Load(Ss4Playback *p){
#ifdef __AVR__
    AudioRead(p->next,&p->frame,SS4_FRAME_BYTES);
#else
    memcpy(&p->frame,ss4_frame_data+p->next,SS4_FRAME_BYTES);
#endif
    uint16_t offset=p->frame.box[0].type|((uint16_t)(uint8_t)p->frame.box[0].left<<8);
    uint8_t count=p->frame.count&7;
    if(count){
#ifdef __AVR__
        AudioRead(Ss4Bank(p)+SS4_BOX_POOL_OFFSET+offset,p->frame.box,count*sizeof(Ss4Box));
#else
        memcpy(p->frame.box,ss4_frame_data+Ss4Bank(p)+SS4_BOX_POOL_OFFSET+offset,count*sizeof(Ss4Box));
#endif
    }
    memset(p->frame.box+count,0,(7-count)*sizeof(Ss4Box));
    if(p->frame.count&32){
#ifdef __AVR__
        AudioRead(Ss4Bank(p)+SS4_BOX_POOL_OFFSET+offset+count*sizeof(Ss4Box),p->frame.box+5,10);
#else
        memcpy(p->frame.box+5,ss4_frame_data+Ss4Bank(p)+SS4_BOX_POOL_OFFSET+offset+count*sizeof(Ss4Box),10);
#endif
    }
    p->next+=SS4_FRAME_BYTES;
    p->left--;
    p->remaining=p->frame.duration;
#ifdef SS4_WEAPON_COUNT
    if(game.fighter[p==ss4+1].state==SS4_G_WEAPON)Ss4WeaponFrame(p==ss4+1);
#endif
    Fighter *recovering=game.fighter+(p==ss4+1);
    if(recovering->state==G_DOWNED&&(recovering->air_attack&128)&&
       (p->frame.count&72)==72){
        uint8_t i=p==ss4+1,side=!!(p->frame.count&16);
        /* The original prone hurt script pauses the existing down timer.
         * Its late wait is the captured wait plus the difference in hit age. */
        uint8_t down_age=BYTE(ss4_down_hurt_age[FighterIdentity(i)][side]);
#ifdef SS4_WEAPON_COUNT
        if(game.dizzy_threshold[i]&1)down_age=BYTE(ss4_bare_down_age[FighterIdentity(i)][side]);
#endif
        p->remaining+=down_age-(recovering->air_attack&127);
        recovering->air_attack=0;
    }
#ifdef SS4_ART_BASE
    if(recovering->state==SS4_G_ART){if(p->frame.count&128)Ss4ArtWarp(p==ss4+1);return;}
    if(recovering->state==SS4_G_HELD)return;
#endif
    uint8_t i=p==ss4+1,id=game.special_strength[i];
    if((game.fighter[i].state==G_RISE||game.fighter[i].state==G_THROWN)&&(p->frame.count&16)){
        uint8_t face=game.fighter[i].x>game.fighter[i^1].x;
        game.fighter[i].face=game.reaction[i].forced=face;
    }
    if((p->frame.count&192)&&game.fighter[i].state==G_UPPERCUT&&id!=255){
        uint16_t placement=WORD(ss4_direct_specials[id].teleport_distance);
        if(placement){
            Fighter *f=game.fighter+i;
            uint16_t distance=placement&32767;
            if(p->frame.count&64)f->face=(f->x>game.fighter[i^1].x)^(placement>>15);
            if(p->frame.count&128){
                int16_t x=game.fighter[i^1].x*2+ss4[i^1].fraction+(f->face?distance:-(int16_t)distance);
                f->x=Clamp(x>>1);
                p->fraction=x>=0&&x<=ARENA_RIGHT*2?(x&1):0;
            }
        }
    }
}
#endif
SS4_SHARED void Ss4StartIndex(Ss4Playback *p,uint8_t clip,uint16_t index){
    /* Ss4Load replaces these old collision bytes before the next contact
     * check. Borrow them for the four-byte directory entry rather than
     * adding a live stack buffer across the interruptible SPI read. */
    uint8_t *descriptor=(uint8_t *)p->frame.box;
    p->next=Ss4Bank(p);
#ifdef __AVR__
    AudioRead(p->next+index*SS4_DIRECTORY_BYTES,descriptor,SS4_DIRECTORY_BYTES);
#else
    memcpy(descriptor,ss4_frame_data+p->next+index*SS4_DIRECTORY_BYTES,SS4_DIRECTORY_BYTES);
#endif
    p->left=descriptor[3];
    p->next+=descriptor[0]|((uint16_t)descriptor[1]<<8)|((uint32_t)descriptor[2]<<16);
    p->clip=clip;p->freeze=p->sound_delay=0;
    Ss4Load(p);
}
SS4_SHARED void Ss4Start(Ss4Playback *p,uint8_t clip){
    uint16_t index=clip;
#ifdef SS4_WEAPON_COUNT
    uint8_t i=p==ss4+1;
    if(game.dizzy_threshold[i]&1)index=WORD(ss4_unarmed_map[FighterIdentity(i)][clip]);
#endif
    Ss4StartIndex(p,clip,index);
}
SS4_SHARED const Ss4JumpPoint *Ss4Jump(uint8_t i){
    uint8_t path=game.jump_dx[i];
    const Ss4Profile *profile=ss4_profiles+FighterIdentity(i);
    /* The Slash engine does not use the inherited SFA2 velocity state.
     * Cache this tick's two-byte trajectory point in that checksummed slot. */
    Ss4JumpPoint *point=(Ss4JumpPoint *)&game.air[i].height;
    uint32_t offset=game.fighter[i].state==SS4_G_LEAP?SS4_DWORD(ss4_leap_paths[FighterIdentity(i)]):SS4_DWORD(profile->jump_offset[path]);
    uint32_t address=Ss4Bank(ss4+i)+offset+(uint16_t)game.hit_age[i]*2;
#ifdef __AVR__
    AudioRead(address,point,sizeof *point);
#else
    memcpy(point,ss4_frame_data+address,sizeof *point);
#endif
    return point;
}
SS4_SHARED uint8_t Ss4Advance(Ss4Playback *p){
    if(--p->remaining)return 1;
    if(!p->left)return 0;
    Ss4Load(p);return 1;
}
SS4_SHARED void Ss4State(uint8_t i,uint8_t state,uint8_t clip){
    if(game.fighter[i].state==SS4_G_COMBO&&state!=SS4_G_COMBO)
        game.pending_normal[i]=game.combo_hits[i]=game.juggle_hits[i]=0;
    State(&game.fighter[i],state);
    Ss4Start(ss4+i,clip);
    ss4_cue[i]=0;
}
/* Final-round launches and No Contest use separate original sprite streams. */
#if defined(__AVR__) && SS4_ASM
void Ss4Knockout(uint8_t victim,uint8_t finisher); /* ss4_asm.S */
#else
SS4_SHARED void Ss4Knockout(uint8_t victim,uint8_t finisher){
    uint8_t winner=victim^1,identity=FighterIdentity(victim);
    Fighter *f=game.fighter+victim;
    uint8_t final=game.fighter[winner].wins!=0;
    uint8_t clip=final?BYTE(ss4_final_clips[identity]):SS4_KO;
    uint8_t ready_clip=BYTE(ss4_execution_reactions[identity][FighterIdentity(winner)][0]);
    uint8_t ready=final&&finisher&&ready_clip!=255;
    if(ready)clip=ready_clip;
    Ss4State(victim,G_KO,clip);
    f->air_attack=final+ready;
    /* Final blows the arcade plays at full speed: the finish-ready stalls,
     * whose winners take their stance within 90 fields. */
    if(final&&(ready||BYTE(ss4_final_victory_after[identity])<90))f->hit_done=4;
    /* Otherwise the arcade freezes the winner until field 26 after the
     * knockout, however short the blow's own pause. */
    else ss4[winner].freeze=25;
    const uint8_t *delay=final?ss4_final_defeat_delay_sfx:ss4_defeat_delay_sfx;
    ss4[victim].sound_delay=BYTE(delay[identity]);
    if(final){
        game.visual_effect[victim].life=0;
        game_sfx[victim]=(game.normal_move[winner]&3)==3?SS4_SOUND_KO_FINAL_BLUNT:SS4_SOUND_KO_FINAL_SLASH;
        f->face=game.reaction[victim].forced;
    }
    game.motion[winner].qcf.step=game.motion[winner].qcf.timer=0;
}
#endif
SS4_SHARED void Ss4SystemSound(uint8_t lane,uint8_t owner,uint8_t kind,uint8_t phase);
static void Ss4FinishInput(uint8_t i,uint16_t input,uint16_t edge){
    Fighter *victim=game.fighter+(i^1),*winner=game.fighter+i;
    if(game.match_over!=i+1||victim->state!=G_KO||victim->air_attack!=2)return;
    OriginalMotion *q=&game.motion[i].qcf;
    uint16_t forward=winner->face?G_LEFT:G_RIGHT;
    if(q->timer&&!--q->timer)q->step=0;
    uint8_t step=q->step;
    uint16_t expected=step<2?G_DOWN:step==2?G_UP:forward;
    if(step<5&&(edge&expected)){q->step=++step;q->timer=30;}
    if(step==5&&(input&forward)&&(edge&G_X)){
        uint8_t facing=winner->face;
        uint8_t attacker=FighterIdentity(i),defender=FighterIdentity(i^1),delay=ss4[i^1].sound_delay;
        Ss4State(i,SS4_G_EXECUTE,BYTE(ss4_execution_clips[attacker][defender]));
        
        Ss4State(i^1,G_KO,BYTE(ss4_execution_reactions[defender][attacker][1]));
        ss4[i^1].sound_delay=delay;
        victim->air_attack=1;victim->face=!facing;
        game.reaction[i^1].phase=0;
        Ss4SystemSound(i,i,4,0);
    }
}
static void Samsho4Round(void){
    game_seconds=60;
    memset(game.visual_effect,0,sizeof game.visual_effect);
    ss4_counter_index=37;
    for(uint8_t i=0;i<2;i++){
        ss4[i].fraction=ss4[i].tap=ss4[i].motion=0;
        ss4_rage[i]=ss4_rage_left[i]=0;
        game.super[i]=game_meter_flash[i]=0;
        Ss4Start(ss4+i,SS4_IDLE);
    }
}
#if defined(__AVR__) && SS4_ASM
/* ss4_asm.S: move a fighter by its frame (Ss4ApplyFrame) or by dx with a
 * given height (Ss4Apply), with landing sounds and the viewport limit. */
void Ss4Apply(uint8_t i,uint8_t height,int8_t dx);
void Ss4ApplyFrame(uint8_t i);
#else
static void Ss4Move(uint8_t i,int8_t dx){
    Ss4Playback *p=ss4+i;
    Fighter *f=game.fighter+i;
    int16_t x=f->x*2+p->fraction+dx;
    /* Keep both fighters inside one viewport while allowing them to move
     * together across the wider arena. */
    int16_t other=game.fighter[i^1].x*2;
    if(x<other-256)x=other-256;
    if(x>other+256)x=other+256;
    f->x=Clamp(x>>1);
    p->fraction=x>=0&&x<=ARENA_RIGHT*2?(x&1):0;
}
static void Ss4Apply(uint8_t i,uint8_t height,int8_t dx);
/* Move a fighter by its current frame, mirrored by its facing. */
static __attribute__((noinline)) void Ss4ApplyFrame(uint8_t i){Ss4Apply(i,ss4[i].frame.height,game.fighter[i].face?-ss4[i].frame.dx:ss4[i].frame.dx);}
static void Ss4Apply(uint8_t i,uint8_t height,int8_t dx){
    uint8_t lift=((uint16_t)height*15+14)/28;
    Fighter *f=game.fighter+i;
    if(!lift&&f->lift&&!game_sfx[i]&&(f->state==G_JUMP||f->state==G_FALL||
       f->state==G_DOWNED||f->state==G_RISE||(f->state==G_KO&&!f->air_attack)))
        game_sfx[i]=f->state==G_JUMP||ss4[i].clip==SS4_FALL?SS4_SOUND_LAND:SS4_SOUND_KO_BOUNCE;
    if(f->state==G_KO&&f->air_attack){
        if(ss4[i].frame.count&128){
            if(!(f->hit_done&1))game_sfx[i]=SS4_SOUND_KO_BOUNCE;
            f->hit_done|=1;
        }else f->hit_done&=~1;
    }
    f->lift=lift;
    Ss4Move(i,dx);
}
#endif
static uint8_t Ss4WalkClip(const Fighter *f,uint16_t input){
    return !!(input&G_RIGHT)!=f->face?SS4_WALK_FORWARD:SS4_WALK_BACK;
}
#ifdef SS4_EXTENDED_CUES
SS4_SHARED void Ss4Cue(uint8_t lane,uint8_t owner,uint8_t request,uint8_t casting);
SS4_SHARED void Ss4CueLater(uint8_t i,const uint8_t *pair);
#endif
#ifdef SS4_BARE_CUES
static uint8_t Ss4BareMove(uint8_t i,uint8_t move);
/* A bare-handed attack's own cast cue, once its state is set. */
static __attribute__((noinline)) void Ss4BareStart(uint8_t i){
    if(game.dizzy_threshold[i]&1)Ss4CueLater(i,ss4_bare_sound[FighterIdentity(i)][Ss4BareMove(i,game.normal_move[i])]);
}
/* Attacker i's bare-handed impact cue (field 2, 3) or guard cue (4) on the
 * victim; field 5 is a third contact, whose cue ss4_bare_third lists. */
SS4_SHARED __attribute__((noinline)) void Ss4BareImpactCue(uint8_t i,uint8_t move,uint8_t field){
    uint8_t fighter=FighterIdentity(i),row=Ss4BareMove(i,move),cue=BYTE(ss4_bare_sound[fighter][row][field==5?2:field]);
#ifdef SS4_BARE_THIRD
    for(uint8_t n=0;n<sizeof ss4_bare_third/3&&field==5;n++)
        if(BYTE(ss4_bare_third[n][0])==fighter&&BYTE(ss4_bare_third[n][1])==row)cue=BYTE(ss4_bare_third[n][2]);
#endif
    game_sfx[i^1]=0;Ss4Cue(i^1,i,cue,0);
}
#endif
static void Ss4StartAttack(uint8_t i,uint8_t move,uint8_t state,uint8_t clip){
    game.normal_move[i]=move;game.air_guard[i]=0;
    Ss4State(i,state,clip);
    uint8_t fighter=FighterIdentity(i);
    ss4[i].sound_delay=BYTE(ss4_swing_delay_sfx[fighter][move]);
    if(!ss4[i].sound_delay)game_sfx[i]=BYTE(ss4_swing_sfx[fighter][move]);
#ifdef SS4_BARE_CUES
    Ss4BareStart(i);
#endif
    if(state==G_JUMP)game.fighter[i].air_attack=1;
}
SS4_SHARED __attribute__((noinline)) void Ss4SystemSound(uint8_t lane,uint8_t owner,uint8_t kind,uint8_t phase){
    if(kind<4&&!(BYTE(ss4_system_sound_mask[FighterIdentity(owner)][kind])&(1<<phase)))return;
    /* Keep the deep collision stack free of audio SPI work. The foreground
     * service consumes this deterministic request after simulation returns. */
    game.pending_special[lane]=(owner<<7)|(kind<<3)|phase;
    game_sfx[lane]=SS4_SOUND_ACTION_CAST0+lane+(phase?2:0);
}
static void Ss4SystemAttack(uint8_t i,uint8_t kind){
    uint8_t identity=FighterIdentity(i),id=BYTE(ss4_system_lookup[identity][kind]);
    game.special_strength[i]=id;game.normal_move[i]=kind==0?2:kind==1?7:11;
    Ss4State(i,G_UPPERCUT,BYTE(ss4_direct_specials[id].clip));
    ss4[i].sound_delay=BYTE(ss4_system_sound_delay[identity][kind]);
    if(!ss4[i].sound_delay)Ss4SystemSound(i,i,kind,0);
#ifdef SS4_BARE_CUES
    Ss4BareStart(i);
#endif
    Ss4Apply(i,ss4[i].frame.height,0);
}
#if defined(__AVR__) && SS4_ASM
uint8_t Ss4DownTarget(uint8_t i,uint8_t ranged); /* ss4_asm.S */
#else
static uint8_t Ss4DownTarget(uint8_t i,uint8_t ranged);
#endif
SS4_SHARED uint8_t Ss4RecoveryEarly(uint8_t i){
    uint8_t side=!!(ss4[i].frame.count&16),identity=FighterIdentity(i);
    if(ss4[i].clip==BYTE(ss4_down_hurt[identity][side]))return 2;
#ifdef SS4_WEAPON_COUNT
    if(game.dizzy_threshold[i]&1)return BYTE(ss4_bare_recovery_timing[identity][side]);
#endif
    return BYTE(ss4_recovery_timing[identity][side]);
}
static void Ss4DownAttack(uint8_t i){
    uint8_t identity=FighterIdentity(i);
    game.normal_move[i]=2;game.qcb[i].step=0;
    Ss4State(i,SS4_G_DOWN_ATTACK,BYTE(ss4_down_attack[identity][0]));
    ss4[i].sound_delay=BYTE(ss4_down_sound_delay[identity]);
    if(!ss4[i].sound_delay)Ss4SystemSound(i,i,8,0);
    Ss4ApplyFrame(i);
}
#if defined(__AVR__) && SS4_ASM
void Ss4LeapTick(uint8_t i),Ss4LeapStart(uint8_t i,uint8_t height); /* ss4_asm.S */
#else
/* The existing AirMotion/checksum storage holds the hop's latched target
 * velocity, fractional X, initial integer Y and phase. Curves remain in SPI. */
static void Ss4LeapTick(uint8_t i){
    Fighter *f=game.fighter+i;Ss4Playback *p=ss4+i;
    AirMotion *air=game.air+i;
    uint8_t identity=FighterIdentity(i),phase=air->landing;
    if(!phase){
        uint8_t age=++game.hit_age[i];
        if(age==19)Ss4Start(p,BYTE(ss4_leap_clips[identity][1]));
        else if(age&&!Ss4Advance(p))p->remaining=1;
        Ss4Jump(i);
        int16_t height=air->height+air->vy;
        if(height<0){height=0;air->landing=1;}
        p->frame.height=height;
        int16_t fixed=air->fraction+air->vx;
        air->fraction=fixed&255;
        Ss4Apply(i,height,fixed>>8);return;
    }
    if(phase==1){
        air->landing=2;Ss4Start(p,BYTE(ss4_leap_clips[identity][2]));
        Ss4SystemSound(i,i,9,1);
    }else if(!Ss4Advance(p)){
        if(phase==4){Ss4State(i,G_IDLE,SS4_IDLE);Ss4Apply(i,0,0);return;}
        phase=phase==2&&!f->hit_done?3:4;
        air->landing=phase;Ss4Start(p,BYTE(ss4_leap_clips[identity][phase]));
    }
    Ss4Apply(i,0,0);
}
static void Ss4LeapStart(uint8_t i,uint8_t height){
    Fighter *f=game.fighter+i;AirMotion *air=game.air+i;
    int16_t gap=(game.fighter[i^1].x-f->x)*2+ss4[i^1].fraction-ss4[i].fraction;
    f->face=gap<0;
    if(gap<0)gap=-gap;
    if(gap>84)gap=84;
    Ss4State(i,SS4_G_LEAP,BYTE(ss4_leap_clips[FighterIdentity(i)][0]));
    air->vy=height;air->fraction=air->landing=0;
    game.hit_age[i]=41+height;
    uint8_t fields=Ss4Jump(i)->height;
    air->vx=((uint16_t)gap<<8)/fields;
    if(f->face)air->vx=-air->vx;
    game.hit_age[i]=255;
    Ss4SystemSound(i,i,9,0);Ss4LeapTick(i);
}
#endif
static void Ss4GroundAttack(uint8_t i,uint8_t move,uint8_t crouch){
    Fighter *f=game.fighter+i;
    Ss4Playback *p=ss4+i;
    int16_t gap=f->x-game.fighter[i^1].x;
    if(gap<0)gap=-gap;
    uint8_t kind=crouch?8:gap*2>BYTE(ss4_profiles[FighterIdentity(i)].near_distance)?4:0;
    uint8_t state=move==3?(crouch?G_CROUCH_KICK:G_KICK):(crouch?G_CROUCH_PUNCH:G_PUNCH);
    Ss4StartAttack(i,kind+move,state,SS4_ATTACK+kind+move);
    Ss4ApplyFrame(i);
}
#if defined(__AVR__) && SS4_ASM
/* ss4_asm.S: the guard break. */
uint8_t Ss4Guardable(uint8_t i),Ss4GuardRange(uint8_t i);
void Ss4GuardSound(uint8_t i),Ss4GuardPlace(uint8_t i),Ss4GuardContact(uint8_t i,uint16_t input,uint8_t eligible);
#else
static uint8_t Ss4Guardable(uint8_t i){
    Fighter *f=game.fighter+i;
    return f->hp&&!f->lift&&f->state!=G_JUMP&&f->state!=G_KO&&
        f->state!=G_FALL&&f->state!=G_DOWNED&&
        (f->state!=G_RISE||ss4[i].clip==BYTE(ss4_heal_turn[FighterIdentity(i)]))&&
        f->state!=G_THROW&&f->state!=G_THROWN&&f->state!=SS4_G_EVADE;
}
static uint8_t Ss4GuardRange(uint8_t i){
    int16_t gap=(game.fighter[i].x-game.fighter[i^1].x)*2+ss4[i].fraction-ss4[i^1].fraction;
    if(gap<0)gap=-gap;
    return gap<=BYTE(ss4_guard_range[FighterIdentity(i)][FighterIdentity(i^1)]);
}
static void Ss4GuardSound(uint8_t i){
    uint8_t kind=game.special_strength[i],victim=game.fighter[i].state==G_THROWN;
    uint8_t delay=BYTE(ss4_guard_sound_delay[FighterIdentity(i)][!kind?4:victim?kind+1:kind-1]);
    if(delay==255)return;
    ss4[i].sound_delay=delay;
    if(!delay)Ss4SystemSound(i,i,!kind?5:victim?7:kind+4,!kind?1:victim?kind-1:0);
}
SS4_SHARED void Ss4ArtPlace(uint8_t i,int16_t x);
static void Ss4GuardPlace(uint8_t i){
    Fighter *f=game.fighter+i;
    if(f->state!=G_THROWN||!(ss4[i].frame.count&64))return;
    int16_t dx=ss4[i].frame.dx;
    uint8_t face=game.reaction[i].forced;
    /* Back-facing push poses pivot around the same 64-unit hold point. */
    if(f->face!=face)dx=-128-dx;
    Ss4ArtPlace(i,game.fighter[i^1].x*2+ss4[i^1].fraction+(face?-dx:dx));
}
static void Ss4GuardContact(uint8_t i,uint16_t input,uint8_t eligible){
    Fighter *a=game.fighter+i,*b=game.fighter+(i^1);
    uint8_t identity=FighterIdentity(i);
    if(a->state!=G_THROW||game.special_strength[i]||a->age!=BYTE(ss4_guard_timing[identity]))return;
    if(!eligible||!Ss4GuardRange(i)){Ss4GuardSound(i);return;}
    uint8_t face=a->face;
    uint8_t pull=!!(input&(face?G_RIGHT:G_LEFT));
    game.special_strength[i]=game.special_strength[i^1]=pull+1;
    Ss4State(i,G_THROW,BYTE(ss4_guard_lookup[identity][pull+1]));
    Ss4State(i^1,G_THROWN,BYTE(ss4_guard_lookup[FighterIdentity(i^1)][pull+3]));
    game.reaction[i^1].forced=!face;
    if(pull){a->face^=1;b->face=!face;}
    Ss4GuardSound(i);Ss4GuardSound(i^1);Ss4GuardPlace(i^1);
}
#endif
/* MVS Haohmaru accepts up to 13 fields from one direction to the next
 * and from the diagonal to the slash press. A neutral or forward/back finish retains the
 * command. Keep the facing bit with the phase across cross-ups. */
#if defined(__AVR__) && SS4_ASM
uint16_t Ss4Motions(uint8_t i,uint16_t input); /* ss4_asm.S */
#else
static uint8_t Ss4Motion(Ss4Playback *p,uint16_t input,uint8_t face){
    uint16_t toward=face?G_LEFT:G_RIGHT,away=toward^G_LEFT^G_RIGHT;
    uint16_t dir=input&(G_UP|G_DOWN|G_LEFT|G_RIGHT);
    uint8_t facing=face<<3,timer=p->motion>>4;
    uint8_t phase=timer&&(p->motion&8)==facing?p->motion&7:0;
    if(phase)timer--;
    else timer=0;
    if(dir==toward&&(phase!=3&&phase!=1)){
        phase=1;timer=13;
    }else if(dir==away&&(phase!=6&&phase!=4)){
        phase=4;timer=13;
    }else if(dir==G_DOWN&&(phase==1||phase==4)){
        phase++;timer=13;
    }else if((phase==2&&dir==(G_DOWN|toward))||(phase==5&&dir==(G_DOWN|away))){
        phase++;timer=13;
        p->tap=0; /* Rolling through the diagonal is part of the motion. */
    }
    p->motion=(timer<<4)|facing|phase;
    return phase==3?0:phase==6?1:255;
}
static uint8_t Ss4QuarterCircle(uint8_t i,uint16_t input,uint8_t face){
    /* Reuse otherwise dormant SFA2 motion storage in the checksummed Game. */
    OriginalMotion *q=&game.motion[i].qcf;
    uint16_t forward=face?G_LEFT:G_RIGHT;
    uint16_t dir=input&(G_UP|G_DOWN|G_LEFT|G_RIGHT);
    uint8_t facing=face<<3;
    uint8_t phase=q->timer&&(q->step&8)==facing?q->step&7:0;
    if(phase)q->timer--;
    if(dir==G_DOWN&&phase==0){phase=1;q->timer=13;}
    else if(dir==(G_DOWN|forward)&&phase==1){phase=2;q->timer=13;}
    else if(dir==(G_DOWN|(forward^G_LEFT^G_RIGHT))&&phase==1){phase=4;q->timer=13;}
    else if(dir==forward&&phase==2){phase=3;q->timer=13;ss4[i].tap=0;}
    else if(dir==(forward^G_LEFT^G_RIGHT)&&phase==4){phase=5;q->timer=13;ss4[i].tap=0;}
#ifdef SS4_WEAPON_COUNT
    else if(dir==forward&&phase==5){phase=6;q->timer=13;ss4[i].tap=0;}
#endif
    q->step=facing|phase;
    return phase==3?2:phase==5?3:phase==6?4:255;
}
#endif
#ifdef SS4_EXTENDED_CUES
SS4_SHARED __attribute__((noinline)) void Ss4Cue(uint8_t lane,uint8_t owner,uint8_t request,uint8_t casting){
    if(!request)return;
    game.pending_special[lane]=(owner<<7)|request;
    game_sfx[lane]=(casting?SS4_SOUND_ACTION_CAST0:SS4_SOUND_ACTION_HIT0)+lane;
}
/* Play a fighter's own {request,delay} cue now, or when sound_delay runs out. */
SS4_SHARED __attribute__((noinline)) void Ss4CueLater(uint8_t i,const uint8_t *pair){
    uint8_t request=BYTE(pair[0]),delay=BYTE(pair[1]);
    game_sfx[i]=0;ss4[i].sound_delay=delay;ss4_cue[i]=request;
    if(!delay){Ss4Cue(i,i,request,1);ss4_cue[i]=0;}
}
#endif
#ifdef SS4_ART_BASE
#include "samsho4_arts.inc"
#endif
/* The arcade plays the C version of a special for A+B pressed together, except
 * Sogetsu's Tsukigakure (214) and Gaira's Tsukamuzo (421), which take B.
 * Measured by pressing every motion with A+B for all 13 fighters in MAME. */
static uint8_t Ss4ChordButton(uint8_t i,uint16_t input,uint16_t edge,uint8_t column,uint8_t move){
    if((input&(G_B|G_Y))!=(G_B|G_Y)||!(edge&(G_B|G_Y))||column>=4)return move;
    uint8_t id=FighterIdentity(i);
    return (id==4&&column==3)||(id==9&&column==1)?1:2;
}
#if defined(__AVR__) && SS4_ASM
uint8_t Ss4SpecialInput(uint8_t i,uint8_t motion,uint8_t quarter,uint8_t move); /* ss4_asm.S */
#else
static uint8_t Ss4SpecialInput(uint8_t i,uint8_t motion,uint8_t quarter,uint8_t move){
    Ss4Playback *p=ss4+i;
#ifdef SS4_WEAPON_COUNT
    if(game.dizzy_threshold[i]&1)return 0;
#endif
    if(move<4){
        uint8_t fighter=FighterIdentity(i);
        uint8_t special=motion<2?BYTE(ss4_special_lookup[fighter][motion][move]):255;
        uint8_t old=!fighter&&!motion&&!move;
        if(!old&&special==255&&quarter<4){motion=quarter;special=BYTE(ss4_special_lookup[fighter][motion][move]);}
#ifdef SS4_ART_BASE
        if(special!=255&&special>=SS4_ART_BASE){
            special-=SS4_ART_BASE;
#ifdef SS4_FLAME_ART
            special=Ss4FlameArt(i,special,move);
#endif
            return Ss4ArtStart(i,special);
        }
#endif
        if(old||special!=255){
        p->motion=game.motion[i].qcf.timer=0;
        game.special_strength[i]=special;
        game.normal_move[i]=2;
        uint8_t clip=old?SS4_HAOH_UPPERCUT:BYTE(ss4_direct_specials[special].clip);
        Ss4State(i,G_UPPERCUT,clip);
        game_sfx[i]=!fighter&&!motion?SS4_SOUND_UPPERCUT:BYTE(ss4_swing_sfx[fighter][move]);
        if(special!=255&&special>=SS4_SPECIAL_SOUND_BASE&&special<SS4_SYSTEM_BASE)
            game_sfx[i]=BYTE(ss4_special_sfx[special-SS4_SPECIAL_SOUND_BASE][0]);
#ifdef SS4_ART_CUES
        else if(special<SS4_SPECIAL_SOUND_BASE&&BYTE(ss4_direct_cue[special][0]))Ss4CueLater(i,ss4_direct_cue[special]);
#endif
        Ss4Apply(i,p->frame.height,0);
        return 1;
        }
    }
    if(FighterIdentity(i)==0&&quarter==2&&move<3&&!game.projectile[i].active&&!game.shot_fraction[i]){
        game.motion[i].qcf.timer=0;
        game.shot_strength[i]=move;
        Ss4State(i,G_FIREBALL,BYTE(ss4_tornado[move].cast));
        game_sfx[i]=SS4_SOUND_TORNADO_CAST;
        Ss4Apply(i,p->frame.height,0);
        return 1;
    }
    return 0;
}
#endif
#ifdef SS4_WEAPON_COUNT
#include "samsho4_weapons.inc"
#endif
#ifdef SS4_COMBO_NODE_COUNT
#include "samsho4_combos.inc"
#else
#define Ss4ComboFlags(i) 0
#endif
#if defined(__AVR__) && SS4_ASM
uint8_t Ss4DownedTick(uint8_t i,uint16_t input,uint16_t edge); /* ss4_asm.S */
#endif
static void Ss4Update(uint8_t i,uint16_t input,uint16_t edge){
    Fighter *f=game.fighter+i;
    Ss4Playback *p=ss4+i;
    if(p->sound_delay&&!--p->sound_delay){
        uint8_t identity=FighterIdentity(i);
#ifdef SS4_EXTENDED_CUES
        if(ss4_cue[i]){Ss4Cue(i,i,ss4_cue[i],1);ss4_cue[i]=0;}
        else
#endif
        if(f->state==SS4_G_DOWN_ATTACK)Ss4SystemSound(i,i,8,0);
        else if(f->state==G_THROW||f->state==G_THROWN){
            uint8_t kind=game.special_strength[i],victim=f->state==G_THROWN;
            Ss4SystemSound(i,i,!kind?5:victim?7:kind+4,!kind?1:victim?kind-1:0);
        }else if(f->state==G_UPPERCUT&&game.special_strength[i]>=SS4_SYSTEM_BASE)
            Ss4SystemSound(i,i,(BYTE(ss4_direct_specials[game.special_strength[i]].overhead)>>3)&3,0);
        else game_sfx[i]=f->state==SS4_G_VICTORY?BYTE(ss4_victory_events[identity+(f->wins>=2?SS4_FIGHTER_COUNT:0)][1]):
                    f->state==G_KO?(f->air_attack?BYTE(ss4_final_defeat_sfx[identity]):BYTE(ss4_defeat_sfx[identity])):
                    BYTE(ss4_swing_sfx[identity][game.normal_move[i]]);
    }
    if(p->tap&15)p->tap--;
    if(!p->freeze&&Ready(f))f->face=f->x>game.fighter[i^1].x;
    uint8_t motion=255,quarter=255;
    if(!game.round_delay){
#if defined(__AVR__) && SS4_ASM
        uint16_t both=Ss4Motions(i,input);
        motion=both;quarter=both>>8;
#else
        motion=Ss4Motion(p,input,f->face);
        quarter=Ss4QuarterCircle(i,input,f->face);
#endif
#ifdef SS4_ART_BASE
        Ss4ArtHistory(i,input,edge);
#endif
    }
#ifdef SS4_ART_BASE
    /* Substitutions answer a strike even while its impact is held. */
    if(f->state==G_HIT&&Ss4ArtInput(i,input,edge,motion,3))return;
    if(f->state==SS4_G_HELD)return;
#ifdef SS4_CHAIN_ART
    if(f->state==SS4_G_ART&&Ss4ArtChain(i,edge,quarter))return;
#endif
    if(!p->freeze&&IsNormal(f)&&Ss4ArtInput(i,input,edge,motion,5))return;
    /* The run command's downward step already starts the skid. */
    if(f->state==SS4_G_RUN&&Ss4ArtInput(i,input,edge,motion,2))return;
#endif
#ifdef SS4_NORMAL_CANCEL_FLAGS
    if(IsNormal(f)&&p->clip==SS4_ATTACK+game.normal_move[i]){
        uint8_t move=AttackButton(edge),timer=game.air_guard[i]&15;
        if(timer)game.air_guard[i]=(game.air_guard[i]&240)|(timer-1);
        uint8_t command=motion<2?motion:quarter;
        if(move<4&&command<4)game.air_guard[i]=(command<<6)|(Ss4ChordButton(i,input,edge,command,move)<<4)|8;
        if(!p->freeze&&(p->frame.count&128)&&(game.air_guard[i]&15)){
            uint8_t queued=game.air_guard[i];
            if(Ss4SpecialInput(i,queued>>6,queued>>6,(queued>>4)&3)){game.air_guard[i]=0;return;}
        }
    }
#endif
    if(f->state==SS4_G_EXECUTE){
        f->x=game.fighter[i^1].x;
        if(!Ss4Advance(p)){
            int8_t ending=p->frame.box[6].right;
            f->x=Clamp(f->x+(f->face?-ending:ending));
            if(p->frame.count&64)f->face^=1;
            Ss4State(i,G_IDLE,SS4_IDLE);
        }else f->air_attack=p->frame.dx;
        Ss4Apply(i,p->frame.height,0);return;
    }
#ifdef SS4_COMBO_NODE_COUNT
    if(f->state==SS4_G_COMBO){Ss4ComboTick(i,input,edge);return;}
#endif
#ifdef SS4_WEAPON_COUNT
    if(!Ready(f)&&((game.dizzy_pending>>(i*2))&3)){
        game.dizzy_pending&=~(3<<(i*2));game.air_guard[i]=0;
    }
#endif
    if(p->freeze){p->freeze--;return;}
#ifdef SS4_ART_BASE
    if(f->state==SS4_G_ART){Ss4ArtTick(i);return;}
#endif
#ifdef SS4_WEAPON_COUNT
    if(f->state==SS4_G_WEAPON){Ss4WeaponTick(i);return;}
    if(Ss4WeaponInput(i,input,edge,quarter))return;
#endif
    if(f->state==SS4_G_LEAP){Ss4LeapTick(i);return;}
    if(f->state==G_THROW){
        if(f->age<255)f->age++;
    }
#if defined(__AVR__) && SS4_ASM
    if(Ss4DownedTick(i,input,edge))return;
#else
    /* 485e6 queues healing in the controller HP delta. A pursuit's hurt
     * transition does not discard a point already accepted on that field. */
    if((f->state==G_DOWNED||(f->state==G_FALL&&(f->air_attack&128)))&&(game.air_guard[i]&128)){
        if(f->hp<G_MAX_HP)f->hp++;
        if(game.air_guard[i]&64)game.visual_effect[i]=(Ss4VisualEffect){f->x,0,SS4_HEAL_FX_TAG,SS4_HEAL_FX_FIELDS};
        game.air_guard[i]&=3;
    }
    if(f->state==G_DOWNED){
        /* Reuse dormant SFA2 counters: consumed healing fields plus lock/
         * healed flags, and the release timer plus queued HP/effect bits. */
        uint8_t *used=game.hit_age+i,*wait=game.air_guard+i;
        uint8_t choice=game.pending_normal[i];
        uint8_t side=!!(p->frame.count&16);
        if(choice){
            game.pending_normal[i]=0;
            /* Recovery input and motion follow the fighter's facing. The
             * incoming strike may have used the opposite recoil direction. */
            game.reaction[i].forced=f->face;
            uint8_t clip=(*used&64)?BYTE(ss4_heal_lookup[FighterIdentity(i)][side]):
                BYTE(ss4_recovery_lookup[FighterIdentity(i)][side][choice-1]);
            Ss4State(i,G_RISE,clip);
            Ss4Apply(i,p->frame.height,game.reaction[i].forced?-p->frame.dx:p->frame.dx);
            return;
        }
        if(f->age<255)f->age++;
        /* The ROM checks pure horizontal input on age two, locks age three,
         * then accepts up/diagonal-up or horizontal through age 63. Queue
         * for the next actor update, including a released one-field tap. */
        uint8_t early=Ss4RecoveryEarly(i);
        uint8_t timer=*wait&3;
        if(timer){
            timer--;*wait=(*wait&~3)|timer;
            if(timer==1)game.pending_normal[i]=1;
        }
        if(!game.pending_normal[i]&&(f->age==early||(f->age>=early+2&&f->age<early+62)||(*used&128))){
            uint16_t direction=input&(G_UP|G_DOWN|G_LEFT|G_RIGHT);
            uint16_t toward=f->face?G_LEFT:G_RIGHT;
            if(direction==G_DOWN&&f->age!=early){
                if((*used&31)<28){
                    *used=(*used+1)|128;*wait=(*wait&~3)|3;
                    if(edge&(G_B|G_Y|G_X|G_A)){
                        *wait|=128;
                        if(!(*used&64))*wait|=64;
                        *used|=64;
                    }
                }
            }else if(direction==toward&&!(*used&128))choice=2;
            else if(direction==(toward^G_LEFT^G_RIGHT)&&!(*used&128))choice=3;
            else if(f->age!=early&&(direction==G_UP||direction==(G_UP|G_LEFT)||direction==(G_UP|G_RIGHT)))choice=1;
            if(choice)game.pending_normal[i]=choice;
        }
        if(*used&128)p->remaining=2;
    }
#endif
    if(f->state==G_FIREBALL){
        const Ss4Tornado *profile=ss4_tornado+game.shot_strength[i];
        if(++f->age==BYTE(profile->spawn)){
            uint8_t speed=BYTE(profile->speed);
            game.projectile[i]=(Projectile){f->x*2+p->fraction+(f->face?-(int8_t)speed:speed),1,f->face,0};
            game_sfx[i]=SS4_SOUND_TORNADO_RELEASE;
        }
    }
    if(f->state==SS4_G_VICTORY){
        if(f->age<255)f->age++;
        if(!Ss4Advance(p)){
            uint8_t delay=p->sound_delay;
            uint8_t hold=f->wins>=2?BYTE(ss4_final_holds[FighterIdentity(i)]):SS4_VICTORY_HOLD;
            if(p->clip!=hold)f->age=0;
            Ss4Start(p,hold);
            p->sound_delay=delay;
        }
        Ss4ApplyFrame(i);
        return;
    }
    if(f->state==SS4_G_DOWN_ATTACK){
        if(++f->age==BYTE(ss4_down_miss_delay[FighterIdentity(i)])&&!f->hit_done)Ss4SystemSound(i,i,8,3);
    }
    if(f->state==SS4_G_EVADE)f->age++;
    if(f->state==G_KO&&f->air_attack==1&&p->clip==BYTE(ss4_final_clips[FighterIdentity(i)])){
        if(f->age<255)f->age++;
        uint8_t after=BYTE(ss4_final_victory_after[FighterIdentity(i)]);
#ifdef SS4_WEAPON_COUNT
        if(game.dizzy_threshold[i]&1)after=BYTE(ss4_bare_final_after[FighterIdentity(i)]);
#endif
        if(f->age>=after)game.reaction[i].phase=5;
    }
    if(f->state==G_KO&&!p->left&&p->remaining==1){game.reaction[i].phase=5;return;}
    uint8_t move=AttackButton(edge);
    uint8_t down_buffer=game.qcb[i].step;
    if(down_buffer)game.qcb[i].step--;
    else if((input&(G_UP|G_DOWN|G_LEFT|G_RIGHT))==(G_DOWN|(f->face?G_LEFT:G_RIGHT)))game.qcb[i].step=21;
    if(Ready(f)||(f->state==G_RISE&&p->clip==BYTE(ss4_heal_turn[FighterIdentity(i)])&&
       ((input&(G_UP|G_DOWN|G_LEFT|G_RIGHT))||move!=255))){
        uint16_t toward=f->face?G_LEFT:G_RIGHT;
        uint16_t away=toward^G_LEFT^G_RIGHT;
#ifdef SS4_COMBO_NODE_COUNT
        if((input&(G_X|G_A|G_Y))==(G_X|G_A)&&(edge&(G_X|G_A))
#ifdef SS4_WEAPON_COUNT
           &&!(game.dizzy_threshold[i]&1)
#endif
          ){
            game.combo_hits[i]=game.pending_normal[i]=game.juggle_hits[i]=0;
            game.normal_move[i]=0;Ss4ComboBegin(i,0);return;
        }
#endif
#ifdef SS4_ART_BASE
        if(Ss4ArtInput(i,input,edge,motion<2?motion:quarter,0))return;
#endif
        if((input&(G_Y|G_X))==(G_Y|G_X)&&(edge&(G_Y|G_X))){Ss4SystemAttack(i,0);return;}
        if(Ss4SpecialInput(i,motion,quarter,Ss4ChordButton(i,input,edge,motion<2?motion:quarter,move)))return;
        if(move<3&&down_buffer&&Ss4DownTarget(i,1)){Ss4DownAttack(i);return;}
        if(move==3){
            if((input&G_DOWN)&&(input&(toward|away))){Ss4SystemAttack(i,input&toward?3:2);return;}
            if(!(input&G_DOWN)&&(input&toward)){Ss4SystemAttack(i,1);return;}
        }
        if(move==2&&!(input&(G_UP|G_DOWN))&&((input&(G_LEFT|G_RIGHT))==toward||
           (input&(G_LEFT|G_RIGHT))==away)&&Ss4Guardable(i^1)&&Ss4GuardRange(i)){
            game.special_strength[i]=0;
            Ss4State(i,G_THROW,BYTE(ss4_guard_lookup[FighterIdentity(i)][0]));
            Ss4Apply(i,p->frame.height,0);return;
        }
        if((input&(G_B|G_Y))==(G_B|G_Y)&&(edge&(G_B|G_Y))){
            int16_t gap=f->x-game.fighter[i^1].x;
            if(gap<0)gap=-gap;
            uint8_t clip=gap<=BYTE(ss4_profiles[FighterIdentity(i)].near_distance)/2?SS4_BEHIND:SS4_DODGE;
            Ss4State(i,SS4_G_EVADE,clip);
            Ss4ApplyFrame(i);
            return;
        }
        if(input&G_UP){
            if(move<3&&Ss4DownTarget(i,0)){Ss4LeapStart(i,0);return;}
            uint8_t path=(input&toward)?1:(input&away)?2:0;
            game.jump_dx[i]=path;
            game.hit_age[i]=0;
            Ss4State(i,G_JUMP,path==1?SS4_JUMP_FORWARD:path==2?SS4_JUMP_BACK:SS4_JUMP);
            game_sfx[i]=SS4_SOUND_JUMP;
            const Ss4JumpPoint *point=Ss4Jump(i);
            int8_t dx=point->dx;
            Ss4Apply(i,point->height,f->face?-dx:dx);
            return;
        }
        uint16_t horizontal=input&(G_LEFT|G_RIGHT);
        if((horizontal==G_LEFT||horizontal==G_RIGHT)&&(edge&horizontal)&&!(input&G_DOWN)&&move==255){
            uint8_t side=horizontal==G_RIGHT?128:0;
            if((p->tap&15)&&(p->tap&128)==side){
                p->tap=0;
                uint8_t run=horizontal==toward;
                Ss4State(i,run?SS4_G_RUN:SS4_G_BACKHOP,run?SS4_RUN:SS4_BACKHOP);
                Ss4ApplyFrame(i);
                return;
            }
            p->tap=side|12;
        }
        if(move!=255){
            Ss4GroundAttack(i,move,!!(input&G_DOWN));
            return;
        }
        uint8_t walking=!!(input&G_RIGHT)!=!!(input&G_LEFT);
        uint8_t state=(input&G_DOWN)?G_CROUCH:walking?G_WALK:G_IDLE;
        uint8_t clip=state==G_CROUCH?SS4_CROUCH:state==G_WALK?Ss4WalkClip(f,input):SS4_IDLE;
        if(state!=f->state||p->clip!=clip)Ss4State(i,state,clip);
        else if(!Ss4Advance(p))Ss4Start(p,clip);
    }else if(f->state==G_JUMP){
        uint8_t previous_height=((Ss4JumpPoint *)&game.air[i].height)->height;
        if(move<3&&!f->air_attack&&game.hit_age[i]<6&&previous_height<=36&&Ss4DownTarget(i,0)){
            Ss4LeapStart(i,previous_height);return;
        }
#ifdef SS4_ART_BASE
        if(!f->air_attack&&previous_height>8&&Ss4ArtInput(i,input,edge,motion,1))return;
#endif
        uint8_t age=++game.hit_age[i];
        const Ss4Profile *profile=ss4_profiles+FighterIdentity(i);
        if(age>=BYTE(profile->jump_length[game.jump_dx[i]])){
            Ss4State(i,G_IDLE,SS4_IDLE);
            Ss4Apply(i,0,0);return;
        }
        const Ss4JumpPoint *point=Ss4Jump(i);
        uint8_t height=point->height;
        if(move!=255&&!f->air_attack&&height){
            Ss4StartAttack(i,12+move,G_JUMP,SS4_ATTACK+12+move);
        }else if(!Ss4Advance(p)){
            /* Keep the final attack pose until the measured landing sequence. */
            p->remaining=1;
        }
        if(!height&&p->clip>=SS4_ATTACK&&p->clip<SS4_ATTACK+16)
            Ss4Start(p,SS4_LAND);
        int8_t dx=point->dx;
        Ss4Apply(i,height,f->face?-dx:dx);
        return;
    }else if(f->state==SS4_G_RUN&&p->clip==SS4_RUN){
        if(move!=255){
            uint8_t clip=BYTE(ss4_dash_attacks[FighterIdentity(i)][move]);
            Ss4StartAttack(i,4+move,SS4_G_DASH_ATTACK,clip);
            Ss4ApplyFrame(i);
            return;
        }
        if(!(input&(f->face?G_LEFT:G_RIGHT)))Ss4Start(p,SS4_RUN_STOP);
        else if(!Ss4Advance(p))Ss4Start(p,SS4_RUN);
    }else if(!Ss4Advance(p)){
        if(f->state==G_FALL&&game.shot_fraction[i^1]){p->remaining=1;return;}
        if(f->state==G_KO){p->remaining=1;return;}
        Fighter *opponent=game.fighter+(i^1);
        if(f->state==G_HIT&&opponent->state==G_UPPERCUT&&(opponent->hit_done&128)){
            uint8_t id=game.special_strength[i^1];
            /* Captured direct chains knock down on their last hit. The fall
             * bit therefore supplies the complete 1..6-hit mask for free. */
            uint8_t hits=id==255?3:(BYTE(ss4_direct_specials[id].fall)<<1)-1;
            if((opponent->hit_done&hits)!=hits){p->remaining=1;return;}
        }
        if(f->state==G_RISE&&f->face!=(f->x>opponent->x))
            Ss4State(i,G_RISE,BYTE(ss4_heal_turn[FighterIdentity(i)]));
        else Ss4State(i,G_IDLE,SS4_IDLE);
    }
    if(f->state==G_FALL||f->state==G_DOWNED||f->state==G_RISE){
        if(p->frame.count&64){
            if(f->state!=G_DOWNED){f->age=0;game.pending_normal[i]=0;game.hit_age[i]=game.air_guard[i]=0;}
            f->state=G_DOWNED;
        }else if(p->frame.count&128){f->state=G_RISE;game.pending_normal[i]=0;}
    }
    uint8_t face=f->face;
    if(f->state==G_HIT||f->state==G_BLOCK||f->state==G_CROUCH_BLOCK||
       f->state==G_FALL||f->state==G_DOWNED||f->state==G_RISE||f->state==G_KO||f->state==G_THROWN)
        face=game.reaction[i].forced;
    Ss4Apply(i,p->frame.height,f->state==G_THROWN&&(p->frame.count&64)?0:face?-p->frame.dx:p->frame.dx);
}

SS4_SHARED uint32_t Ss4Type(uint8_t type,uint8_t hurt){
#ifdef __AVR__
    #ifdef SS4_METADATA_OFFSET
    return Ss4MetaLong((uint16_t)(hurt?&ss4_box_types[type].hurt:&ss4_box_types[type].attack));
#else
    return pgm_read_dword(hurt?&ss4_box_types[type].hurt:&ss4_box_types[type].attack);
#endif
#else
    return hurt?ss4_box_types[type].hurt:ss4_box_types[type].attack;
#endif
}
#if !(defined(__AVR__) && SS4_ASM)
static uint8_t Ss4DownTarget(uint8_t i,uint8_t ranged){
    uint8_t target=i^1;
    if(!game.fighter[target].hp||ss4[target].frame.height)return 0;
    int16_t gap=(game.fighter[target].x-game.fighter[i].x)*2+ss4[target].fraction-ss4[i].fraction;
    if(gap<0)gap=-gap;
    if(ranged&&gap>SS4_DOWN_RANGE)return 0;
    for(uint8_t n=0;n<(ss4[target].frame.count&7);n++)
        if((Ss4Type(ss4[target].frame.box[n].type,1)&0x40000200UL)==0x40000200UL)return 1;
    return 0;
}
#endif
#if !(defined(__AVR__) && SS4_ASM)
static uint8_t Ss4Overlap(const Ss4Box *a,const Ss4Box *b,int16_t dx,int16_t dy,uint8_t faces){
    int8_t al=a->left,ar=a->right,bl=b->left,br=b->right;
    if(faces&1){al=-a->right;ar=-a->left;}
    if(faces&2){bl=-b->right;br=-b->left;}
    return dx>=(al-br)*4&&dx<=(ar-bl)*4&&dy>=(a->bottom-b->top)*4&&dy<=(a->top-b->bottom)*4;
}
#endif
SS4_SHARED uint8_t Ss4Height(uint8_t i){
#ifdef SS4_ART_BASE
    if(game.fighter[i].state==SS4_G_ART){
        int16_t height=ss4[i].frame.height+game.air[i].vx;
        return height<0?0:height>255?255:height;
    }
#endif
    return game.fighter[i].state==G_JUMP?((Ss4JumpPoint *)&game.air[i].height)->height:ss4[i].frame.height;
}
static uint8_t Ss4Resshin(uint8_t i){
    uint8_t id=game.special_strength[i];
    return game.fighter[i].state==G_UPPERCUT&&id!=255&&BYTE(ss4_direct_specials[id].overhead)==1;
}
#ifdef SS4_WEAPON_COUNT
static uint8_t Ss4BareMove(uint8_t i,uint8_t move){
    if(game.fighter[i].state==SS4_G_DASH_ATTACK)return 20+(move&3);
    if(game.fighter[i].state==G_UPPERCUT){
        uint8_t id=game.special_strength[i];
        for(uint8_t n=0;n<4;n++)if(id==BYTE(ss4_system_lookup[FighterIdentity(i)][n]))return 16+n;
    }
    return move;
}
SS4_SHARED const Ss4BareImpact *Ss4BareAt(uint8_t i,uint8_t move,uint8_t phase){
    return &ss4_bare_profiles[FighterIdentity(i)][Ss4BareMove(i,move)][phase&1];
}
#endif
#ifdef SS4_ART_BASE
#include "samsho4_art_hits.inc"
#endif
#if defined(__AVR__) && SS4_ASM
uint16_t Ss4Connect(uint8_t i); /* ss4_asm.S */
#else
static uint16_t Ss4Connect(uint8_t i){
    Fighter *a=game.fighter+i,*b=game.fighter+(i^1);
#ifdef SS4_ART_BASE
    if(b->state==SS4_G_HELD)return 0;
    if(a->state==SS4_G_ART)return Ss4ArtConnect(i);
#endif
    const Ss4Frame *attack=&ss4[i].frame,*defense=&ss4[i^1].frame;
    /* Attack headers borrow the downed flag for the third hit-phase bit.
     * Reaction clips retain their original downed/get-up flag meanings. */
    uint8_t phase=a->state==SS4_G_LEAP?0:((attack->count>>3)&3)|((attack->count>>4)&4);
    uint8_t special=a->state==G_UPPERCUT||a->state==SS4_G_COMBO;
    if((a->hit_done&(1<<phase))||!b->hp||(b->state==G_FALL&&!(a->state==SS4_G_COMBO&&game.special_strength[i]>1))||
       (b->state==G_THROWN&&(defense->count&64))||
       (b->state==SS4_G_EVADE&&ss4[i^1].clip==SS4_DODGE&&b->age>=1&&b->age<=21)||
       (!special&&a->state!=SS4_G_LEAP&&a->state!=SS4_G_DOWN_ATTACK&&a->state!=SS4_G_DASH_ATTACK&&(ss4[i].clip<SS4_ATTACK||ss4[i].clip>=SS4_ATTACK+16||(!IsNormal(a)&&!a->air_attack))))return 0;
    uint8_t box_damage=FighterIdentity(i)!=0||a->state==SS4_G_COMBO||a->state==SS4_G_LEAP||a->state==SS4_G_DOWN_ATTACK||a->state==SS4_G_DASH_ATTACK;
    int16_t dx=(b->x-a->x)*2+ss4[i^1].fraction-ss4[i].fraction;
    int16_t dy=(int16_t)Ss4Height(i^1)-Ss4Height(i);
    uint8_t faces=a->face|(b->face<<1);
    for(uint8_t n=0;n<(attack->count&7);n++){
        const Ss4Box *box=attack->box+n;
        uint32_t mask=Ss4Type(box->type,0);
        if(!(mask&0x80000000UL))continue;
        uint8_t raw=box_damage?BYTE(ss4_box_types[box->type].raw):0;
#ifdef SS4_COMBO_NODE_COUNT
        if(a->state==SS4_G_COMBO){
            uint8_t hit[2]; /* raw, earliest age */
            Ss4ComboRead(i,game.special_strength[i]*SS4_COMBO_NODE_BYTES+3+phase*3,hit,2);
            raw=hit[0];
            if(a->age<hit[1])continue;
            if(raw&&game.special_strength[i]>1&&(b->state==G_HIT||b->state==G_FALL))
                return ((uint16_t)raw<<8)|(phase<<2)|Ss4ComboFlags(i)|1;
        }
#endif
        if(special&&a->state!=SS4_G_COMBO){
            uint8_t id=game.special_strength[i];
            raw=id==255?(phase?SS4_HAOH_UPPERCUT_RAW1:SS4_HAOH_UPPERCUT_RAW0):
                BYTE(ss4_direct_specials[id].raw[phase]);
        }
#ifdef SS4_WEAPON_COUNT
        if((game.dizzy_threshold[i]&1)&&a->state!=SS4_G_LEAP&&a->state!=SS4_G_DOWN_ATTACK)raw=BYTE(Ss4BareAt(i,game.normal_move[i],phase)->raw);
#endif
        if((box_damage||special)&&!raw)continue;
        // Confirmed direct chains retain their follow-up hits
        // while the defender remains in the preceding hit reaction.
        if(phase&&(a->hit_done&128)&&b->state==G_HIT&&
           (a->hit_done&((1<<phase)-1))==((1<<phase)-1))
            return ((uint16_t)raw<<8)|(phase<<2)|Ss4ComboFlags(i)|1;
        for(uint8_t m=0;m<(defense->count&7);m++){
            const Ss4Box *target=defense->box+m;
            uint32_t hurt=Ss4Type(target->type,1);
            if((hurt&0x40000000UL)&&(mask&hurt&0x0fffffffUL)&&Ss4Overlap(box,target,dx,dy,faces))
                return ((uint16_t)raw<<8)|(phase<<2)|Ss4ComboFlags(i)|(1+BYTE(ss4_box_types[target->type].counter));
        }
    }
    return 0;
}
#endif
#if defined(__AVR__) && SS4_ASM
void Ss4Separate(void); /* ss4_asm.S */
#else
static void Ss4Separate(void){
    Fighter *a=game.fighter,*b=game.fighter+1;
    if((a->lift&&!Ss4Resshin(0))||(b->lift&&!Ss4Resshin(1))||
       a->state==G_KO||b->state==G_KO||
#ifdef SS4_ART_BASE
       a->state==SS4_G_HELD||b->state==SS4_G_HELD||
#endif
       (a->state==G_THROWN&&(ss4[0].frame.count&64))||
       (b->state==G_THROWN&&(ss4[1].frame.count&64)))return;
    const Ss4Frame *f0=&ss4[0].frame,*f1=&ss4[1].frame;
    if(!(f0->count&7)||!(f1->count&7)||BYTE(ss4_box_types[f0->box[0].type].kind)||
       BYTE(ss4_box_types[f1->box[0].type].kind))return;
    int16_t gap=a->x-b->x;
    uint8_t left=gap?gap>0:a->face;
    Fighter *l=game.fighter+left,*r=game.fighter+(left^1);
    const Ss4Box *lb=ss4[left].frame.box,*rb=ss4[left^1].frame.box;
    int16_t span=2*((l->face?-lb->left:lb->right)-(r->face?-rb->right:rb->left));
    int16_t overlap=span-(r->x-l->x);
    if(overlap<=0)return;
    int16_t start=(l->x+r->x-span)/2;
    if(start<0)start=0;
    if(start>ARENA_RIGHT-span)start=ARENA_RIGHT-span;
    l->x=start;r->x=start+span;
    ss4[0].fraction=ss4[1].fraction=0;
}
#endif
SS4_SHARED __attribute__((noinline)) void Ss4ImpactAt(Ss4Impact *impact,uint8_t i,uint8_t move,uint8_t phase){
    uint16_t index=WORD(ss4_impact_offsets[FighterIdentity(i)*16+move]);
    if(index&32768){index&=32767;phase=0;}
    index+=phase;
#ifdef __AVR__
    #ifdef SS4_METADATA_OFFSET
    AudioRead(SS4_METADATA_OFFSET+(uint16_t)(ss4_impacts+index),impact,sizeof *impact);
#else
    memcpy_P(impact,ss4_impacts+index,sizeof *impact);
#endif
#else
    *impact=ss4_impacts[index];
#endif
}
SS4_SHARED __attribute__((noinline)) uint8_t Ss4ScaleDamage(uint8_t damage,uint8_t percent){
    uint16_t fraction=((uint16_t)damage<<8)/100;
    uint8_t scaled=(fraction*percent)>>8;
    return scaled?scaled:1;
}
#if defined(__AVR__) && SS4_ASM
uint8_t Ss4Damage(uint8_t i,uint8_t raw,uint8_t hp,uint8_t rage,uint8_t counter); /* ss4_asm.S */
#else
SS4_SHARED uint8_t Ss4Damage(uint8_t i,uint8_t raw,uint8_t hp,uint8_t rage,uint8_t counter){
    const Ss4Profile *attacker=ss4_profiles+FighterIdentity(i);
    const Ss4Profile *defender=ss4_profiles+FighterIdentity(i^1);
    uint8_t offense=BYTE(attacker->offense),bonus=BYTE(attacker->rage_bonus),defense=BYTE(defender->defense);
#ifdef SS4_WEAPON_COUNT
    if(game.dizzy_threshold[i]&1){offense=BYTE(ss4_bare_damage[FighterIdentity(i)][0]);bonus=BYTE(ss4_bare_damage[FighterIdentity(i)][2]);}
    if(game.dizzy_threshold[i^1]&1)defense=BYTE(ss4_bare_damage[FighterIdentity(i^1)][1]);
    uint8_t damage=Ss4ScaleDamage(raw,offense+(rage?bonus:0));
    damage=Ss4ScaleDamage(damage,defense+(int8_t)BYTE(ss4_low_health[hp>>2]));
    if(counter){
        ss4_counter_index+=(game.tick&3)+1;
        damage=Ss4ScaleDamage(damage,SS4_COUNTER_BASE+(BYTE(ss4_counter_random[ss4_counter_index])&15));
    }
    return damage;
}
#endif
#endif
SS4_SHARED void Ss4RageGain(uint8_t i,uint8_t damage){
    uint16_t *left=ss4_rage_left+i,*rage=ss4_rage+i;
    /* After a Rage Explosion the gauge is gone for the rest of the match. */
    if(*left||(game.dizzy_threshold[i]&SS4_EXPLODED))return;
    const Ss4Profile *profile=ss4_profiles+FighterIdentity(i);
    uint16_t gauge=*rage+(uint16_t)damage*BYTE(profile->rage_gain);
    if(gauge>=SS4_RAGE_CAP){
        gauge=SS4_RAGE_CAP;
#ifdef __AVR__
        *left=WORD(profile->rage_duration);
#else
        *left=profile->rage_duration;
#endif
    }
    *rage=gauge;
    game.super[i]=((uint32_t)gauge*9)>>10;
}
#if defined(__AVR__) && SS4_ASM
void Ss4RageTick(uint8_t i); /* ss4_asm.S */
#else
static void Ss4RageTick(uint8_t i){
    Fighter *f=game.fighter+i;uint16_t *left=ss4_rage_left+i;
    if(*left&&(Ready(f)||(f->state==G_JUMP&&!f->air_attack))){
        if(!--*left){
            ss4_rage[i]=0;
            game.super[i]=0;
        }
    }
    game_meter_flash[i]=*left?(game.tick&4):0;
}
#endif
SS4_SHARED __attribute__((noinline)) void Ss4DownHit(uint8_t i,uint16_t contact,uint8_t traded,uint8_t rage){
    uint8_t victim=i^1,id=FighterIdentity(victim);
    Fighter *a=game.fighter+i,*b=game.fighter+victim;
    uint8_t side=!!(ss4[victim].frame.count&16)||
        (b->state==G_RISE&&ss4[victim].clip==BYTE(ss4_heal_lookup[id][1]));
    uint8_t saved=b->state!=G_DOWNED?64:(game.hit_age[victim]&128)?63:b->age;
    uint8_t damage=Ss4Damage(i,contact>>8,b->hp,rage,0);
    a->hit_done|=1;Ss4RageGain(victim,damage);
    b->hp=b->hp>damage?b->hp-damage:0;
    game.reaction[victim].forced=a->x<b->x;
    if(!traded)ss4[i].freeze=BYTE(ss4_down_attack[FighterIdentity(i)][1]);
    Ss4Visual(victim,SS4_FX_HIT,b->x,59,a->face);
    if(!b->hp){Ss4Knockout(victim,0);game_sfx[victim]=SS4_SOUND_KO;}
    else{
        Ss4State(victim,G_FALL,BYTE(ss4_down_hurt[id][side]));
        b->air_attack=128|saved;
        Ss4SystemSound(victim,victim,8,1+side);
    }
    int8_t dx=ss4[victim].frame.dx;
    Ss4Apply(victim,ss4[victim].frame.height,game.reaction[victim].forced?-dx:dx);
}
#ifdef SS4_COMBO_NODE_COUNT
#if defined(__AVR__) && SS4_ASM
void Ss4ComboHit(uint8_t i,uint16_t input,uint16_t contact,uint8_t rage); /* ss4_asm.S */
#else
static __attribute__((noinline)) void Ss4ComboHit(uint8_t i,uint16_t input,uint16_t contact,uint8_t rage){
    uint8_t victim=i^1,node=game.special_strength[i],phase=(contact>>2)&7;
    Fighter *a=game.fighter+i,*b=game.fighter+victim;
    a->hit_done|=1<<phase;
    game.reaction[victim].forced=a->x<b->x;
    if(!b->lift&&(Ready(b)||b->state==G_BLOCK||b->state==G_CROUCH_BLOCK)&&
       (input&(game.reaction[victim].forced?G_RIGHT:G_LEFT))){
        Ss4Impact attack,defense;Ss4ImpactAt(&attack,i,0,0);Ss4ImpactAt(&defense,victim,(input&G_DOWN)?8:0,0);
        game.pending_normal[i]=game.combo_hits[i]=game.juggle_hits[i]=0;
        if(attack.rebound!=255)Ss4State(i,G_PUNCH,attack.rebound);
        else ss4[i].freeze=attack.guard_pause;
        Ss4State(victim,input&G_DOWN?G_CROUCH_BLOCK:G_BLOCK,defense.guard);
        Ss4Visual(victim,SS4_FX_GUARD,b->x,46,a->face);
        game_sfx[victim]=BYTE(ss4_guard_sfx[FighterIdentity(i)][0]);return;
    }
    uint8_t damage=Ss4Damage(i,contact>>8,b->hp,rage,(contact&3)==2);
    uint8_t column=(game.damage_random>>(i*4))&15;
    uint8_t masks[2],kind; /* falls, scaled */
    Ss4ComboRead(i,node*SS4_COMBO_NODE_BYTES+1,masks,2);
    Ss4ComboRead(i,node*SS4_COMBO_NODE_BYTES+5+phase*3,&kind,1);
    if(column&&(masks[1]&(1<<phase)))damage=Ss4ScaleDamage(damage,BYTE(ss4_combo_rates[column]));
    b->hp=b->hp>damage?b->hp-damage:0;Ss4RageGain(victim,damage);
    if(a->state==SS4_G_COMBO)game.juggle_hits[i]|=128;
    Ss4Visual(victim,SS4_FX_HIT,b->x+(a->face?7:-7),46-b->lift,a->face);
#ifdef SS4_COMBO_CUES
    if(b->hp)Ss4Cue(victim,i,BYTE(ss4_combo_sound[FighterIdentity(i)][node][phase+2]),0);
    else game_sfx[victim]=SS4_SOUND_KO;
#else
    game_sfx[victim]=b->hp?BYTE(ss4_hit_sfx[FighterIdentity(i)][0][0]):SS4_SOUND_KO;
#endif
    if(!b->hp)Ss4Knockout(victim,0);
    else{
        uint8_t clip,fall=masks[0]&(1<<phase);
        Ss4ComboRead(victim,27*SS4_COMBO_NODE_BYTES+kind,&clip,1);
        if(clip==255){Ss4Impact reaction;Ss4ImpactAt(&reaction,victim,0,0);clip=fall?SS4_KNOCKDOWN:reaction.hit;}
        Ss4State(victim,fall?G_FALL:G_HIT,clip);
    }
    int8_t dx=ss4[victim].frame.dx;
    Ss4Apply(victim,ss4[victim].frame.height,game.reaction[victim].forced?-dx:dx);
}
#endif
#endif
SS4_SHARED void Ss4HitNormal(uint8_t i,uint8_t move,uint16_t input,uint8_t traded,uint16_t contact,uint8_t rage);
/* Dispatch before Ss4HitNormal's large frame: an art that connects can grab
 * and load the follow-up clip, the deepest stack path in the game. */
static __attribute__((noinline)) void Ss4Hit(uint8_t i,uint8_t move,uint16_t input,uint8_t traded,uint16_t contact,uint8_t rage){
#ifdef SS4_COMBO_NODE_COUNT
    if(contact&64){Ss4ComboHit(i,input,contact,rage);return;}
#endif
#ifdef SS4_ART_BASE
    if(game.fighter[i].state==SS4_G_ART){Ss4ArtHit(i,input,contact,traded);return;}
#endif
    Ss4HitNormal(i,move,input,traded,contact,rage);
}
#if !(defined(__AVR__) && SS4_ASM) /* ss4_asm.S */
SS4_SHARED __attribute__((noinline)) void Ss4HitNormal(uint8_t i,uint8_t move,uint16_t input,uint8_t traded,uint16_t contact,uint8_t rage){
    if(game.fighter[i].state==SS4_G_DOWN_ATTACK||game.fighter[i].state==SS4_G_LEAP){Ss4DownHit(i,contact,traded,rage);return;}
    uint8_t victim=i^1;
    Fighter *a=game.fighter+i,*b=game.fighter+victim;
    uint8_t phase=(contact>>2)&7;
    uint8_t special=a->state==G_UPPERCUT;
    uint8_t id=game.special_strength[i];
    const Ss4Special *direct=special&&id!=255?ss4_direct_specials+id:0;
    uint8_t normal_phase=special?0:phase;
    Ss4Impact impact,reaction;
    Ss4ImpactAt(&impact,i,move,normal_phase);
    uint8_t reaction_move=move>=12?move-12:move;
#ifdef SS4_REACTION_MOVES
    /* The victim's clip whose recovery and pushback match this attack. */
    if(move<12)reaction_move=BYTE(ss4_reaction_moves[FighterIdentity(i)][FighterIdentity(victim)][move]);
#endif
#ifdef SS4_REACTION_PROBE
    extern int ss4_reaction_probe;if(ss4_reaction_probe>=0&&move<12)reaction_move=ss4_reaction_probe;
#endif
    Ss4ImpactAt(&reaction,victim,reaction_move&15,normal_phase+(reaction_move>>4));
    if(special){
        impact.pause=direct?BYTE(direct->pause[phase]):
            (phase?SS4_HAOH_UPPERCUT_STOP1:SS4_HAOH_UPPERCUT_STOP0);
        impact.rebound=255;
    }
    uint8_t system=direct&&(BYTE(direct->overhead)&4);
#ifdef SS4_WEAPON_COUNT
    uint8_t bare=game.dizzy_threshold[i]&1;
    const Ss4BareImpact *bare_impact=Ss4BareAt(i,move,phase);
    if(bare){
        impact.raw=BYTE(bare_impact->raw)|(BYTE(bare_impact->fall)?128:0);
        impact.pause=BYTE(bare_impact->pause);impact.rebound=255;impact.guard_pause=BYTE(bare_impact->guard_pause);
    }
#endif
    uint8_t overhead=system?(BYTE(direct->overhead)&1):
        (direct&&BYTE(direct->overhead))||move>=12||(FighterIdentity(i)==1&&(move==3||move==7));
    /* Captured reaction motion is relative to the incoming strike. Keep that
     * orientation through hitstun and falls even when the victim faces away. */
    game.reaction[victim].forced=a->x<b->x;
    uint8_t guard=(!b->lift&&(Ready(b)||b->state==G_BLOCK||b->state==G_CROUCH_BLOCK)&&
                   (input&(game.reaction[victim].forced?G_RIGHT:G_LEFT))&&
                   ((system?!(BYTE(direct->overhead)&2):
                     !(move>=8&&move<12&&(BYTE(ss4_low_normals[FighterIdentity(i)])>>(move-8)&1)))||(input&G_DOWN))&&(!overhead||!(input&G_DOWN)));
    uint8_t fighter=FighterIdentity(i);
    a->hit_done|=1<<phase;
    Ss4Visual(victim,guard?SS4_FX_GUARD:SS4_FX_HIT,b->x+(a->face?7:-7),
              (move>=8&&move<12?59:46)-b->lift,a->face);
    if(guard){
        if(move>=12)impact.guard_pause=0;
        if(!traded){
            if(impact.rebound!=255)Ss4Start(ss4+i,impact.rebound);
            else ss4[i].freeze=impact.guard_pause;
        }
        game_sfx[victim]=BYTE(ss4_guard_sfx[fighter][move>=12?move-12:move]);
#ifdef SS4_BARE_CUES
        if(bare)Ss4BareImpactCue(i,move,4);
#endif
        Ss4State(victim,input&G_DOWN?G_CROUCH_BLOCK:G_BLOCK,reaction.guard);
        return;
    }
    if(special&&(!direct||!BYTE(direct->overhead)))a->hit_done|=128;
    uint8_t airborne=!!b->lift;
    uint8_t raw=contact>>8;
    if(!raw)raw=airborne&&move==2?BYTE(ss4_profiles[0].air_heavy_raw):impact.raw&127;
    uint8_t damage=Ss4Damage(i,raw,b->hp,rage,(contact&3)==2);
    Ss4RageGain(victim,damage);
    b->hp=b->hp>damage?b->hp-damage:0;
    game_sfx[victim]=!b->hp?SS4_SOUND_KO:special&&!direct?(phase?SS4_SOUND_UPPERCUT_HIT1:SS4_SOUND_UPPERCUT_HIT0):
        BYTE(ss4_hit_sfx[fighter][move][normal_phase]);
    if(b->hp&&direct&&id>=SS4_SPECIAL_SOUND_BASE&&id<SS4_SYSTEM_BASE)
        game_sfx[victim]=BYTE(ss4_special_sfx[id-SS4_SPECIAL_SOUND_BASE][phase+1]);
    if(b->hp&&system)Ss4SystemSound(victim,i,(BYTE(direct->overhead)>>3)&3,phase+1);
#ifdef SS4_BARE_CUES
    if(b->hp&&bare)Ss4BareImpactCue(i,move,phase==2?5:2+(phase&1));
#endif
    if(!traded)ss4[i].freeze=impact.pause;
    if(!b->hp){
        Ss4Knockout(victim,!traded&&!(game.dizzy_threshold[i]&1)&&a->state==G_PUNCH&&(BYTE(ss4_execution_move_masks[FighterIdentity(victim)][fighter])&(1<<move))&&!b->lift);
#ifdef SS4_WEAPON_COUNT
    }else if(bare){
        uint8_t kind=BYTE(bare_impact->reaction);
        if(game.dizzy_threshold[victim]&1)kind++;
        uint16_t index=WORD(ss4_bare_reactions[FighterIdentity(victim)][kind]);
        uint8_t fall=BYTE(bare_impact->fall)||airborne;
        uint8_t primary=fall?SS4_FALL:reaction.hit;
        Ss4State(victim,fall?G_FALL:G_HIT,primary);
        if(index!=65535)Ss4StartIndex(ss4+victim,primary,index);
#endif
    }else if(special&&fighter<=1&&(!direct||!BYTE(direct->overhead))){
        uint8_t strength=0;
        if(direct)for(uint8_t n=0;n<3;n++)
            if(BYTE(ss4_special_lookup[fighter][0][n])==id){strength=n;break;}
        uint8_t fall=direct?BYTE(direct->fall)&(1<<phase):!!phase;
        uint8_t clip=BYTE(ss4_rising_reactions[FighterIdentity(victim)][fighter][strength][phase]);
        Ss4State(victim,fall?G_FALL:G_HIT,clip);
    }else if(direct){
        uint8_t fall=BYTE(direct->fall)&(1<<phase);
        uint8_t clip=FighterIdentity(victim)==fighter?BYTE(direct->reaction[phase]):
            fall?SS4_KNOCKDOWN:reaction.hit;
#ifdef SS4_SPECIAL_REACTIONS
        /* The victim's own fall whose recovery and travel match the mirror match. */
        if(fall&&FighterIdentity(victim)!=fighter&&id<SS4_SYSTEM_BASE){
            uint8_t chosen=BYTE(ss4_special_reactions[id][FighterIdentity(victim)]);
            if(chosen!=255)clip=chosen;
        }
#endif
#ifdef SS4_SPECIAL_PROBE
        extern int ss4_special_probe;if(ss4_special_probe>=0&&fall&&FighterIdentity(victim)!=fighter)clip=ss4_special_probe;
#endif
        Ss4State(victim,fall?G_FALL:G_HIT,clip);
    }else if((impact.raw&128)||airborne){
        uint8_t same=FighterIdentity(victim)==fighter;
        Ss4State(victim,G_FALL,same&&(impact.raw&128)?impact.hit:SS4_FALL);
    }else{
        Ss4State(victim,G_HIT,reaction.hit);
    }
    int8_t dx=ss4[victim].frame.dx;
    Ss4Apply(victim,ss4[victim].frame.height,game.reaction[victim].forced?-dx:dx);
}
#endif
/* Any attack the human has started, from its first field: the CPU guards
 * against the swing, not only against the active blade. */
static uint8_t Ss4CpuThreat(const Fighter *human){
    uint8_t state=human->state;
    return IsNormal(human)||human->air_attack||state==G_UPPERCUT||state==SS4_G_ART||
        state==SS4_G_COMBO||state==SS4_G_DASH_ATTACK;
}

/* The CPU plays commands through the same parsers as a pad. Its special
 * moves, and the distances at which each connects, were measured by playing
 * them (tools/samsho4_cpu.py). State lives in player two's dormant SFA2 DP
 * tracker: step = 128 | script slot << 4 | position, timer = held fields.
 * Slot 7 is the weapon deflect; position counts directions, then the press. */
extern uint8_t ss4_single_battle;
#define SS4_CPU_SCRIPT 128
#if defined(__AVR__) && SS4_ASM
/* ss4_asm.S has the CPU's commands; these are the C pieces it calls. */
uint16_t Ss4CpuInput(void);
uint8_t Ss4CpuEarly(void){return Ss4RecoveryEarly(1);}
int16_t Ss4CpuWeaponGap(void){return Ss4WeaponGap(1);}
#else
/* ROM 31b58: personality seed, clock, relative HP and own HP band choose
 * the armed Slash mood. Store its 96 boolean entries as twelve bytes. */
static uint8_t Ss4CpuRecoveryMood(uint8_t identity,uint8_t seed,uint8_t hp,uint8_t opponent,uint8_t seconds){
    uint8_t mood=BYTE(ss4_cpu_mood_selector[identity][seed]);
    if(mood!=2)return mood&1;
    uint8_t phase=0;
    while(phase<3&&seconds>=BYTE(ss4_cpu_mood_threshold[identity][seed][phase]))phase++;
    int16_t gap=(int16_t)opponent-hp;
    uint8_t entry=(hp?(hp-1)>>5:0)*3+(gap>10?1:gap< -10?2:0);
    return (BYTE(ss4_cpu_mood_bits[identity][seed][phase][entry>>3])>>(entry&7))&1;
}
/* ROM 31e40/31ede/3209a: default MVS rank, weighted bucket, downed row. */
static uint8_t Ss4CpuRecoveryChoice(uint8_t identity,uint8_t mood,uint8_t hp,uint8_t seconds,uint8_t roll){
    uint8_t clock=seconds?seconds-1:0;
    clock>>=4;if(clock>5)clock=5;
    uint8_t rank=BYTE(ss4_cpu_recovery_rank[clock][hp?(hp-1)>>5:0]);
    uint8_t bucket=0;
    for(;bucket<7;bucket++){
        uint8_t weight=BYTE(ss4_cpu_recovery_weights[rank][bucket]);
        if(roll<weight)break;
        roll-=weight;
    }
    return BYTE(ss4_cpu_recovery[identity][mood][bucket]);
}

static __attribute__((noinline)) uint16_t Ss4CpuRecover(Fighter *cpu,OriginalMotion *decision){
    uint8_t early=Ss4RecoveryEarly(1);
    if(cpu->age<early||!(decision->step&128)){
        /* Dormant SFA2 per-fighter random byte retains the original one-bit
         * personality for this round without adding simulation SRAM. */
        uint8_t *personality=&game.motion[1].random;
        if(!(*personality&128)){
            game.random=game.random*17+43;*personality=128|(game.random&1);
        }
        game.random=game.random*17+43;
        uint8_t identity=FighterIdentity(1);
        /* The original timer tables use the arcade's packed BCD clock. */
        uint8_t clock=(game_seconds/10)*16+game_seconds%10;
        uint8_t mood=Ss4CpuRecoveryMood(identity,*personality&1,cpu->hp,game.fighter[0].hp,clock);
        uint8_t choice=Ss4CpuRecoveryChoice(identity,mood,cpu->hp,clock,game.random);
        /* 33ade latches roll direction against the live opponent position. */
        decision->step=128|choice|(cpu->x>game.fighter[0].x?16:0);
        decision->timer=0;
    }
    uint8_t choice=decision->step&7;
    if(choice==1)return G_UP;
    if(choice==2||choice==3){
        uint16_t toward=(decision->step&16)?G_LEFT:G_RIGHT;
        return choice==2?toward:toward^G_LEFT^G_RIGHT;
    }
    /* 33bae toggles A every four fields once request 345 starts. The first
     * edge coincides with the late down-input window; healing is +1/8 fields. */
    if(choice==4)return G_DOWN|((cpu->age>=early+1&& !((cpu->age-early-1)&4))?G_B:0);
    return 0;
}

/* A command slot as one word: motion, buttons and flags, near, far. */
static uint32_t Ss4CpuMove(uint8_t slot){
    return SS4_DWORD(*(const uint32_t *)ss4_cpu_moves[FighterIdentity(1)][slot]);
}
/* Pad codes as samsho4_cpu.py writes them: A B C D from 1, then up, down,
 * away and toward in the places of G_UP, G_DOWN, G_LEFT and G_RIGHT. */
static uint16_t Ss4CpuPad(uint8_t code,uint16_t toward){
    uint16_t pad=(code&(G_B|G_Y|G_UP|G_DOWN|G_LEFT|G_RIGHT))|(code&4?G_X:0)|(code&8?G_A:0);
    if(toward==G_LEFT&&(pad&(G_LEFT|G_RIGHT)))pad^=G_LEFT|G_RIGHT;
    return pad;
}
static __attribute__((noinline)) uint16_t Ss4CpuScript(Fighter *cpu,OriginalMotion *d){
    uint8_t slot=(d->step>>4)&7,pos=d->step&15;
    uint8_t motion=SS4_CPU_DEFLECT_MOTION,buttons=8;
    if(slot<SS4_CPU_SLOTS){uint32_t move=Ss4CpuMove(slot);motion=move;buttons=move>>8;}
    uint8_t code=buttons&15;
    d->step++;
    if(!(buttons&64)){
        uint8_t direction=pos<6?BYTE(ss4_cpu_motions[motion][pos]):255;
        if(direction!=255)code=direction;
        else{
            d->step=0;
            code|=BYTE(ss4_cpu_motions[motion][pos-1]);
        }
    }else if(pos&1)code=0;
    else if(pos>=8)d->step=0;
    return Ss4CpuPad(code,cpu->face?G_LEFT:G_RIGHT);
}
/* A random slot whose measured range covers the distance, or 255. With
 * want set, the slot must carry those flags; shots wait for the last one. */
static __attribute__((noinline)) uint8_t Ss4CpuPick(uint8_t distance,uint8_t want,uint8_t roll){
    uint8_t found=255,count=0;
#ifdef SS4_WEAPON_COUNT
    if(game.dizzy_threshold[1]&SS4_UNARMED)return 255;
#endif
    uint8_t busy=game.projectile[1].active||game.shot_fraction[1];
    for(uint8_t n=0;n<SS4_CPU_SLOTS;n++){
        uint32_t move=Ss4CpuMove(n);
        uint8_t buttons=move>>8;
        if((uint8_t)move==255||(buttons&want)!=want||((buttons&16)&&busy))continue;
        if(distance<(uint8_t)(move>>16)||distance>(uint8_t)(move>>24))continue;
        if(!count++||roll%count==0)found=n;
        roll=roll*5+1;
    }
    return found;
}
static uint16_t Ss4CpuStart(Fighter *cpu,OriginalMotion *d,uint8_t slot){
    d->step=SS4_CPU_SCRIPT|(slot<<4);d->timer=0;
    return Ss4CpuScript(cpu,d);
}

static __attribute__((noinline)) uint16_t Ss4CpuInput(void){
    Fighter *human=game.fighter,*cpu=human+1;
    OriginalMotion *decision=&game.motion[1].dp;
    if(game.round_delay||game.match_over){decision->step=decision->timer=0;return 0;}
    uint8_t state=cpu->state;
    if(state==G_DOWNED)return Ss4CpuRecover(cpu,decision);
    /* A started command finishes, also through a cancelable normal. */
    if(decision->step&SS4_CPU_SCRIPT)return Ss4CpuScript(cpu,decision);
    int16_t gap=human->x-cpu->x;
    uint16_t toward=gap<0?G_LEFT:G_RIGHT,away=toward^G_LEFT^G_RIGHT;
    uint8_t distance=gap<0?-gap:gap;
    uint8_t near=BYTE(ss4_profiles[FighterIdentity(1)].near_distance)/2;
    /* Later opponents on the route react sooner and more often. */
    uint8_t level=ss4_single_battle>7?7:ss4_single_battle;
    game.random=game.random*17+43;
    uint8_t roll=game.random,chance=roll<96+level*20;
    uint8_t threat=Ss4CpuThreat(human),bare=0;
    /* The human's swing reaches as far as its own close range, with a margin. */
    uint8_t far=BYTE(ss4_profiles[FighterIdentity(0)].near_distance)/2;
    uint8_t reach=distance<far+32&&threat;
    uint8_t slot=Ss4CpuPick(distance,human->state==G_JUMP?32:0,roll);
#ifdef SS4_WEAPON_COUNT
    bare=game.dizzy_threshold[1]&SS4_UNARMED;
    if(Ready(cpu)&&bare&&(game.dizzy_threshold[1]&SS4_DROPPED)){
        int16_t weapon=Ss4WeaponGap(1);
        /* Fetch it unless that means walking into a swing. */
        if(weapon!=0x7fff&&(!reach||(weapon<0)!=(toward==G_LEFT))){
            if(weapon>=-SS4_WEAPON_PICKUP_RANGE&&weapon<=SS4_WEAPON_PICKUP_RANGE)
                return G_DOWN|((game.tick&3)<2?G_B:0);
            return weapon<0?G_LEFT:G_RIGHT;
        }
    }
#endif
    if(IsNormal(cpu)){
        /* A connected normal is canceled into a special in range. */
        if(cpu->hit_done&&chance&&level&&slot!=255&&(uint8_t)Ss4CpuMove(slot)<4)
            return Ss4CpuStart(cpu,decision,slot);
        return 0;
    }
    if(state==G_JUMP){
        decision->timer=0;
        if(!cpu->air_attack&&cpu->lift&&distance<near)return human->state==G_JUMP?G_Y:G_X;
        return 0;
    }
    uint8_t guarding=state==G_BLOCK||state==G_CROUCH_BLOCK;
    if(!Ready(cpu)&&!guarding){
        decision->timer=0;
        return state==SS4_G_RUN?game.previous[1]&(G_LEFT|G_RIGHT):0;
    }
    uint8_t incoming=game.projectile[0].active&&((game.projectile[0].x<cpu->x*2)!=game.projectile[0].face);
    uint16_t guard=away|(human->state==G_CROUCH_PUNCH||human->state==G_CROUCH_KICK?G_DOWN:0);
    if(incoming||reach){
        /* Keep a guard while the attack lasts; otherwise decide once. */
        if(decision->timer&&(game.previous[1]&away)){decision->timer--;return guard;}
        if(chance){
#ifdef SS4_WEAPON_COUNT
            if(!bare&&!incoming&&level>=2&&(roll&1)&&distance<far&&IsNormal(human)&&human->age<3&&(game.normal_move[0]&3)==2)
                return Ss4CpuStart(cpu,decision,7);
#endif
            decision->timer=12;
            return guard;
        }
    }
    /* Meet a jump with an uppercut in range; punish an attack that missed. */
    if(slot!=255&&(human->state==G_JUMP?roll<64+level*24:!reach&&chance&&
       (threat&&human->age>=10||human->state==G_FIREBALL||human->state==SS4_G_WEAPON)))return Ss4CpuStart(cpu,decision,slot);
    /* A guard still held, or a swing that cannot reach yet but is within 64
     * pixels of reaching: wait it out. Farther off, walking back to guard
     * would retreat into the corner for as long as the human keeps swinging. */
    if(!incoming&&!reach&&(guarding||(threat&&distance<far+64)))return guard;
    if(decision->timer){decision->timer--;return game.previous[1];}
#ifdef SS4_ART_BASE
    /* On low life from close: the Rage Explosion, then Issen while it lasts. */
    if(level&&chance&&distance<near&&cpu->hp<96)return game.dizzy_threshold[1]&SS4_EXPLODED?G_Y|G_X|G_A:G_B|G_Y|G_X;
#endif
    uint8_t choice=roll>>5;
    if(slot!=255&&distance>near&&Ready(human)&&roll<8+level*6)return Ss4CpuStart(cpu,decision,slot);
#ifdef SS4_COMBO_NODE_COUNT
    /* The C+D combination from close: the route follows each connecting hit. */
    if(choice==2&&distance<near&&!bare&&level)return G_X|G_A;
#endif
    /* Walk, jump, crouch or slash by range: see ss4_cpu_neutral. */
    uint8_t range=distance>near?0:distance>near/2?1:2;
    decision->timer=BYTE(ss4_cpu_neutral[range][choice][1]);
    if(decision->timer)decision->timer+=roll&7;
    return Ss4CpuPad(BYTE(ss4_cpu_neutral[range][choice][0]),toward);
}
#endif
#if defined(__AVR__) && SS4_ASM
void Ss4TornadoTick(uint8_t i,uint16_t input); /* ss4_asm.S */
#else
static __attribute__((noinline)) void Ss4TornadoTick(uint8_t i,uint16_t input){
#ifdef SS4_ART_BASE
    if(game.projectile[i].active>1){Ss4ShotTick(i,input);return;}
#endif
    uint8_t victim=i^1;
    Fighter *b=game.fighter+victim;
    Projectile *shot=game.projectile+i;
    uint8_t strength=game.shot_strength[i];
    const Ss4Tornado *profile=ss4_tornado+strength;
    uint8_t damage;
    if(game.shot_fraction[i]){
        if(--game.shot_fraction[i])return;
        if(b->state!=G_FALL)return;
        damage=18; /* Separate landing damage in the arcade reaction. */
        game_sfx[victim]=SS4_SOUND_TORNADO_LAND;
    }else{
        if(!shot->active)return;
        uint8_t speed=BYTE(profile->speed);
        if(shot->life){
            shot->x+=shot->face?-(int8_t)speed:speed;
        }
        if(shot->life++>=BYTE(profile->life)||shot->x<-24||shot->x>ARENA_RIGHT*2+24){
            shot->active=0;return;
        }
        if(!b->hp||b->state==G_FALL||b->state==G_KO||
           (b->state==G_THROWN&&(ss4[victim].frame.count&64)))return;
        Ss4Box box={0,(int8_t)BYTE(profile->box[0]),(int8_t)BYTE(profile->box[1]),
                      (int8_t)BYTE(profile->box[2]),(int8_t)BYTE(profile->box[3])};
        const Ss4Frame *defense=&ss4[victim].frame;
        int16_t dx=b->x*2+ss4[victim].fraction-shot->x;
        uint8_t faces=shot->face|(b->face<<1);
        uint8_t h=Ss4Height(victim);
        uint8_t hit=0;
        for(uint8_t k=0;k<(defense->count&7);k++){
            const Ss4Box *hurt=defense->box+k;
            /* The E0 tornado attack resolves to 0x80000100 for Haohmaru.
             * Body-only and down-attack-only boxes do not accept it. */
            uint32_t mask=Ss4Type(hurt->type,1);
            if((mask&0x40000000UL)&&(mask&0x00000100UL)&&Ss4Overlap(&box,hurt,dx,h,faces)){hit=1;break;}
        }
        if(!hit)return;
        game.reaction[victim].forced=!shot->face;
        shot->active=0;
        Ss4Impact reaction;Ss4ImpactAt(&reaction,victim,2,0);
        if(!b->lift&&(Ready(b)||b->state==G_BLOCK||b->state==G_CROUCH_BLOCK)&&
           (input&(shot->face?G_LEFT:G_RIGHT))){
            Ss4Visual(i,SS4_FX_GUARD,b->x,46-b->lift,shot->face);
            Ss4State(victim,input&G_DOWN?G_CROUCH_BLOCK:G_BLOCK,reaction.guard);
            if(b->hp>1)b->hp--; /* The MVS guard trace takes one point of chip. */
            game_sfx[victim]=BYTE(ss4_guard_sfx[0][2]);
            return;
        }
        damage=Ss4Damage(i,9,b->hp,!!ss4_rage_left[i],0);
        Ss4Visual(i,SS4_FX_HIT,b->x,46-b->lift,shot->face);
        game_sfx[victim]=SS4_SOUND_TORNADO_HIT;
        Ss4State(victim,G_FALL,FighterIdentity(victim)?SS4_FALL:BYTE(profile->reaction));
        Ss4Apply(victim,ss4[victim].frame.height,0);
        game.shot_fraction[i]=BYTE(profile->landing);
    }
    Ss4RageGain(victim,damage);
    b->hp=b->hp>damage?b->hp-damage:0;
    if(!b->hp){
        game.shot_fraction[i]=0;
        Ss4Knockout(victim,0);
        game_sfx[victim]=SS4_SOUND_KO;
    }
}
#endif
static void Samsho4Step(uint16_t first,uint16_t second){
    for(uint8_t i=0;i<2;i++)if(game.visual_effect[i].life)game.visual_effect[i].life--;
    uint16_t edge0=first&~game.previous[0],edge1=second&~game.previous[1];
    game.previous[0]=first;game.previous[1]=second;
    game_sfx[0]=game_sfx[1]=0;
#ifdef SS4_WEAPON_COUNT
    Ss4WeaponClock(0);Ss4WeaponClock(1);
#endif

    if(game_prefight&&--game_prefight>=48){
        for(uint8_t i=0;i<2;i++)Ss4Update(i,0,0);
        game.previous[0]=game.previous[1]=0;
        return;
    }
    if(game.round_delay){
        Ss4FinishInput(0,first,edge0);Ss4FinishInput(1,second,edge1);
#ifdef SS4_ART_BASE
        /* A throw caught by the end of the round plays out: a held winner
         * could otherwise never take the victory pose. */
        Ss4ArtHold(0,0);Ss4ArtHold(1,0);
#endif
        for(uint8_t i=0;i<2;i++){
            Fighter *f=game.fighter+i;
            Fighter *other=game.fighter+(i^1);
            /* A knockout slows the winner to three updates in sixteen fields
             * until field 200, as the arcade does; the loser's clip was
             * captured slowed. The hit freeze itself runs at full speed. Ss4Knockout
             * marks the finishes without the slowdown. */
            uint8_t elapsed=211-game.round_delay;
            if(f->hp&&!other->hp&&!(other->hit_done&4)&&!ss4[i].freeze&&elapsed>=26&&elapsed<200&&((uint8_t)(elapsed*3+180)&15)>2)continue;
            if(f->state!=SS4_G_VICTORY&&Ready(f)&&f->hp>other->hp&&
               (other->state!=G_KO||(other->air_attack!=2&&game.reaction[i^1].phase==5))){
                uint8_t identity=FighterIdentity(i),final=f->wins>=2;
                Ss4State(i,SS4_G_VICTORY,final?BYTE(ss4_final_victories[identity]):SS4_VICTORY);
                Ss4ApplyFrame(i);
                uint8_t sound=identity+(final?SS4_FIGHTER_COUNT:0);
                ss4[i].sound_delay=BYTE(ss4_victory_events[sound][0]);
                if(!ss4[i].sound_delay)game_sfx[i]=BYTE(ss4_victory_events[sound][1]);
#ifdef SS4_BARE_CUES
                if(game.dizzy_threshold[i]&1)Ss4CueLater(i,ss4_bare_victory_sound[identity][final]);
#endif
                continue;
            }
            Ss4Update(i,0,0);
        }
        /* A loser still standing in a finish-ready stall collapses, as in
         * the arcade when no No Contest is entered. */
        if(game.round_delay==2)for(uint8_t i=0;i<2;i++){
            Fighter *f=game.fighter+i;
            uint16_t clip=WORD(ss4_collapse_clips[FighterIdentity(i)]);
            /* The winner waits for the collapse's end to take its pose. */
            if(f->state==G_KO&&(f->hit_done&4)&&clip!=65535){Ss4StartIndex(ss4+i,255,clip);f->air_attack=1;game.reaction[i].phase=0;}
        }
        if(game.round_delay>1){game.round_delay--;return;}
        if(game.reaction[0].phase!=5&&game.fighter[0].state==G_KO)return;
        if(game.reaction[1].phase!=5&&game.fighter[1].state==G_KO)return;
        for(uint8_t i=0;i<2;i++)
            if(game.fighter[i].hp>game.fighter[i^1].hp&&
               (game.fighter[i].state!=SS4_G_VICTORY||ss4[i].clip!=
                (game.fighter[i].wins>=2?BYTE(ss4_final_holds[FighterIdentity(i)]):SS4_VICTORY_HOLD)||
                game.fighter[i].age<120))return;
        game.round_delay=0;
        if(!game.match_over){Round();game_prefight=148;}
        return;
    }
    if(game.match_over){
        /* The loser's collapse may still be playing. */
        for(uint8_t i=0;i<2;i++)if(game.fighter[i].state==SS4_G_VICTORY||game.fighter[i].state==G_KO)Ss4Update(i,0,0);
        return;
    }
    uint8_t guardable=Ss4Guardable(0)|(Ss4Guardable(1)<<1);
    Ss4Update(0,first,edge0);Ss4Update(1,second,edge1);
    Ss4GuardContact(0,first,guardable&2);Ss4GuardContact(1,second,guardable&1);
    Ss4GuardPlace(0);Ss4GuardPlace(1);
#ifdef SS4_ART_BASE
    Ss4ArtHold(0,guardable);Ss4ArtHold(1,guardable);
#endif
    uint8_t arcade_push=FighterIdentity(0)|FighterIdentity(1);
    if(!arcade_push||game.round_delay)Ss4Separate();
    if(game.round_delay)return;
    /* Resolve overlapping blade and body boxes at the same
     * positions before the push boxes move the fighters apart. */
#ifdef SS4_WEAPON_COUNT
    uint8_t parried=Ss4WeaponParry(0)||Ss4WeaponParry(1);
#else
    uint8_t parried=0;
#endif
    uint16_t hit0=parried?0:Ss4Connect(0),hit1=parried?0:Ss4Connect(1);
    game.damage_random=(game.combo_hits[0]&15)|((game.combo_hits[1]&15)<<4);
    if(arcade_push)Ss4Separate();
    uint8_t move0=game.normal_move[0],move1=game.normal_move[1];
    Ss4RageTick(0);Ss4RageTick(1);
    uint8_t rage0=!!ss4_rage_left[0],rage1=!!ss4_rage_left[1];
    if(hit0)Ss4Hit(0,move0,second,!!hit1,hit0,rage0);
    if(hit1)Ss4Hit(1,move1,first,!!hit0,hit1,rage1);
    if(game.projectile[0].active||game.shot_fraction[0])Ss4TornadoTick(0,second);
    if(game.projectile[1].active||game.shot_fraction[1])Ss4TornadoTick(1,first);
    game.tick++;
    if(!--round_subsecond){round_subsecond=60;if(game_seconds)game_seconds--;}
    if(game_seconds&&game.fighter[0].hp&&game.fighter[1].hp)return;
    for(uint8_t i=0;i<2;i++){
        Fighter *f=game.fighter+i;
        if(f->hp>game.fighter[i^1].hp){
            if(++f->wins==2)game.match_over=i+1;
            game_display_wins[i]=f->wins;
        }
    }
    game_prefight=0;
    game.round_delay=210;
    game.projectile[0].active=game.projectile[1].active=0;
    game.shot_fraction[0]=game.shot_fraction[1]=0;
}

#if defined(__AVR__) && defined(SS4_METADATA_OFFSET)
/* Later frontend code still reads its resident flash route tables. */
#undef BYTE
#undef WORD
#define BYTE(x) pgm_read_byte(&(x))
#define WORD(x) pgm_read_word(&(x))
#endif
