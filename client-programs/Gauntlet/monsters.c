#include "dragon_presentation.h"
unsigned char dragon_scene;
/* Native actor logic with the original NES dispatcher and queue admission.
 * Renderer timing and unsupported special actors remain under validation. */
#include "monsters.h"
#include "monster-animation.h"
#include "special-art.h"
#include "spi-small.h"
#include "saves.h"
extern u8 GameBit(u8 bit);
#include <string.h>
#include <stddef.h>
#include "default/level.h"
#include "audio/game_audio.h"
#define GAUNTLET_DEFINE_HEALTH_TABLE
#include "characters.h"
static const u8 hero_potion_power[8][4] PROGMEM __attribute__((used));
static const u8 hero_shot[4] PROGMEM __attribute__((used));
asm(".global hero_shot,exit_next,Ricochet,ProjectileImpact");
#define STRINGIFY_VALUE_(x) #x
#define STRINGIFY_VALUE(x) STRINGIFY_VALUE_(x)
/* Absolute ELF symbol: test tools can identify the mode without using RAM. */
asm(".global gauntlet_tas_compat\n.set gauntlet_tas_compat," STRINGIFY_VALUE(GAUNTLET_TAS_COMPAT));
asm(".global gauntlet_passwords\n.set gauntlet_passwords," STRINGIFY_VALUE(GAUNTLET_PASSWORDS));
extern volatile u16 s240_x,s240_y;
GAME_STATE u8 monster_paused,monster_stress,monster_active,monster_peak;
GAME_STATE u8 monster_work_limit=2,monster_work,monster_cursor;
GAME_STATE u16 monster_tick,monster_spawns,monster_moves,monster_contacts;
GAME_STATE u16 monster_tiles,monster_tiles_peak,monster_delay_peak;
static u8 marker_x=255,marker_y;
static u16 previous,stress_cell;
asm(".global previous");
GAME_STATE u8 player_enabled=1,player_x=PLAYER_START_X,player_y=PLAYER_START_Y,player_direction;
GAME_STATE u16 player_health=PLAYER_TEST_HEALTH,player_moves,player_attacks,player_kills,player_hits;
#if !GAUNTLET_TAS_COMPAT
GAME_STATE u16 player_px __attribute__((nocommon)),player_py __attribute__((nocommon));
GAME_STATE u16 player_treasure,player_doors;
#else
GAME_STATE u16 player_px,player_py,player_treasure,player_doors;
#endif
GAME_STATE u8 player_keys,player_bombs,player_transition;
extern GAME_STATE u8 gauntlet_level,gauntlet_level_request;
GAME_STATE u8 player_pose,player_rank,player_notice,player_exit;
GAME_STATE u8 player_class=3;
GAME_STATE u16 room_frames;
u8 monster_animation_phase,monster_animation_clock;
#if GAUNTLET_DEADLINE_YIELD
u8 render_enemy_shots;
#endif
/* Mutually exclusive phases: a wall waiting to reveal during gameplay,
 * or the destination while player_transition is active. */
static u8 exit_next;
#define reveal_pending exit_next
/* Transient within PlayerTick; never needed at a UART snapshot boundary. */
static u8 collect_fraction;
Shot shots[2];
GAME_STATE u16 player_shots,shot_hits;
/* Slots 0/1 of the object lookup are reserved for the players' death sacks. */
typedef struct {u8 x,y,keys,bombs;u16 treasure;} Sack;
#define SACK_BASE 120224UL
#define SACK_UPGRADES 120212UL /* Two bytes in the existing snapshot gap. */
static u8 dead_players;
/* NES $09: shared, saturating frame countdown, reloaded by $9885. */
static u8 health_clock,arrival_health_due;
asm(".global health_clock");
#if !GAUNTLET_TAS_COMPAT
/* Conservative: constructors can set this, removals need not clear it. */
static u8 plate_present;
asm(".global plate_present");
#endif
/* Shared frame phase for NES $05 generator direction masks. Keep it
 * separate from per-level actor deadlines and include it in UART snapshots. */
u16 game_frame;
u8 password_key[2];
u8 player_upgrades; /* NES $ac: persistent equipment bits. */
u8 player_teleport; /* Destination slot+1; 255 is the arrival wait. */
/* NES $aa bit1 and $15: repellent remains active until the phase-eight
 * cleanup after its saturating seconds timer reaches zero. */
u8 player_repellent,player_repellent_time;
u8 player_effects[4];
static u8 player_attack,player_invulnerable,player_dirty,player_firing;
/* High bit keeps the key-door queue distinct from triggered wall chains. */
static u8 door_group,door_cursor,interaction_work;
static u8 bomb_cursor=128,bomb_held;
static u8 bomb_class;
asm(".global bomb_class,bomb_cursor,Remove,Move,Reveal,hero_potion_power");
static inline __attribute__((always_inline)) void ReadBulk(u32 a,void *p,u16 n);
#define Read(a,p,n) do {if(__builtin_constant_p(n)&&(n)==1){u32 spi_read_address=(a);*(u8 *)(p)=SpiRamReadU8(spi_read_address>>16,(u16)spi_read_address);}else ReadBulk(a,p,n);} while(0)
#define Write(a,p,n) do {if(__builtin_constant_p(n)&&(n)==1){u32 spi_write_address=(a);SpiRamWriteU8(spi_write_address>>16,(u16)spi_write_address,*(u8 *)(p));}else WriteBulk(a,p,n);} while(0)
/* These bounded arrays never cross banks. Keep their offsets 16-bit. */
#define Read0(a,p,n) do{if(__builtin_constant_p(n)&&(n)==1)*(u8 *)(p)=SpiRamReadU8(0,(a));else SpiRamReadInto(0,(a),(p),(n));}while(0)
#define Write0(a,p,n) do{if(__builtin_constant_p(n)&&(n)==1)SpiRamWriteU8(0,(a),*(u8 *)(p));else SpiRamWriteFrom(0,(a),(p),(n));}while(0)
#define Read1(a,p,n) do{if(__builtin_constant_p(n)&&(n)==1)*(u8 *)(p)=SpiRamReadU8(1,(a));else SpiRamReadInto(1,(a),(p),(n));}while(0)
#define Write1(a,p,n) do{if(__builtin_constant_p(n)&&(n)==1)SpiRamWriteU8(1,(a),*(u8 *)(p));else SpiRamWriteFrom(1,(a),(p),(n));}while(0)
static inline __attribute__((always_inline)) void WriteBulk(u32 a,void *p,u16 n);
GAME_STATE u8 player_count=1,view_player;
u16 player2_buttons;
static struct {
    u16 px,py,health,treasure,moves,cx,cy;
    u8 x,y,direction,keys,bombs,pose,attack,invulnerable,dirty,held,firing,rank,notice,exit,character,upgrades,teleport,repellent,repellent_time;
    u8 effects[4];
} other
#if GAUNTLET_TAS_COMPAT || GAUNTLET_C_REFERENCE
={.character=3}
#endif
; /* FrontendRun selects both default heroes before either context is used. */
/* The sprite renderer needs only these six fields, not a full gameplay swap. */
asm(".global other, player_invulnerable");
_Static_assert(offsetof(__typeof__(other),px)==0&&offsetof(__typeof__(other),py)==2&&
    offsetof(__typeof__(other),health)==4&&offsetof(__typeof__(other),pose)==19&&
    offsetof(__typeof__(other),invulnerable)==21&&offsetof(__typeof__(other),exit)==27&&
    sizeof(other)==37,"Assembly render context layout");
u8 PlayerOtherClass(void){return other.character;}
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
#if GAUNTLET_C_REFERENCE
void SavePlayers(u8 load,u8 *p){
    for(u8 who=0;who<2;++who){
        if(who)PlayerSwap();
        if(load){
            player_class=p[0];player_rank=p[1];player_health=p[2]|((u16)p[3]<<8);
            player_treasure=p[4]|((u16)p[5]<<8);player_keys=p[6];player_bombs=p[7];player_upgrades=p[8];
            player_repellent=player_repellent_time=0;memset(player_effects,0,4);
        }else{
            p[0]=player_class;p[1]=player_rank;p[2]=player_health;p[3]=player_health>>8;
            p[4]=player_treasure;p[5]=player_treasure>>8;p[6]=player_keys;p[7]=player_bombs;p[8]=player_upgrades;
        }
        if(who)PlayerSwap();p+=9;
    }
    if(load)dead_players=(!player_health)|((player_count==2&&!other.health)<<1);
}
#else
asm(".global dead_players");
extern void SavePlayers(u8 load,u8 *p);
#endif
#endif
void PlayerSetOtherClass(u8 hero){other.character=hero&3;}
/* The full context exchange lives next to the actor probes in assembly.
 * Tagged word entries retain the exact sequential byte exchange order. */
extern void PlayerSwap(void);
asm(".global player_dirty, bomb_held, player_firing");
#define SWAP_LAYOUT(field,offset) _Static_assert(offsetof(__typeof__(other),field)==offset,"Assembly player swap offset: " #field)
SWAP_LAYOUT(px,0);SWAP_LAYOUT(py,2);SWAP_LAYOUT(health,4);
SWAP_LAYOUT(treasure,6);SWAP_LAYOUT(moves,8);SWAP_LAYOUT(cx,10);SWAP_LAYOUT(cy,12);
SWAP_LAYOUT(x,14);SWAP_LAYOUT(y,15);SWAP_LAYOUT(direction,16);SWAP_LAYOUT(keys,17);
SWAP_LAYOUT(bombs,18);SWAP_LAYOUT(pose,19);SWAP_LAYOUT(attack,20);
SWAP_LAYOUT(invulnerable,21);SWAP_LAYOUT(dirty,22);SWAP_LAYOUT(held,23);
SWAP_LAYOUT(firing,24);SWAP_LAYOUT(rank,25);SWAP_LAYOUT(notice,26);SWAP_LAYOUT(exit,27);
SWAP_LAYOUT(character,28);SWAP_LAYOUT(upgrades,29);SWAP_LAYOUT(teleport,30);
SWAP_LAYOUT(repellent,31);SWAP_LAYOUT(repellent_time,32);
#undef SWAP_LAYOUT

#if GAUNTLET_TAS_COMPAT
u8 PlayerHurt(void){return player_invulnerable||!player_health;}
#endif
void PlayerJoin(void){
    u8 hero=other.character;
    memset(&other,0,sizeof(other));
#if !GAUNTLET_UZENET
    other.character=hero;
#endif
    other.px=player_px;other.py=player_py;other.x=player_x;other.y=player_y;
    other.cx=s240_x;other.cy=s240_y;
#if GAUNTLET_UZENET
    PlayerJoinClass(hero);
#else
    other.health=GAUNTLET_TEST_PRESET?9999:HeroHealth(hero,0);
#endif
    other.bombs=PLAYER_TEST_BOMBS;player_count=2;
}
#if GAUNTLET_UZENET
#if GAUNTLET_TAS_COMPAT || GAUNTLET_C_REFERENCE
void PlayerJoinClass(u8 hero){
    other.character=hero;
    other.health=GAUNTLET_TEST_PRESET?9999:HeroHealth(hero,0);
}
#endif
#endif
/* Explicit field table excludes renderer pointers and transport state. */
/* SRAM offsets fit twelve bits; the upper nibble encodes length-1.
 * Nibble 15 denotes the second-player context. */
#if GAUNTLET_TAS_COMPAT
#define STATE_FIELD_STORAGE PROGMEM
#else
#define STATE_FIELD_STORAGE __attribute__((used,section(".progmem.data.state_fields")))
#endif
static const u16 state_fields[] STATE_FIELD_STORAGE={
#define FIELD(x) ((u16)&x-0x100+(u16)(sizeof(x)==sizeof(other)?15:sizeof(x)-1)*4096+0*sizeof(char[(sizeof(x)<=15||sizeof(x)==sizeof(other))?1:-1]))
    FIELD(dragon_scene),FIELD(monster_paused),FIELD(monster_stress),FIELD(monster_active),FIELD(monster_peak),
    FIELD(monster_work_limit),FIELD(monster_cursor),FIELD(monster_tick),
    FIELD(previous),
#if GAUNTLET_STRESS_TEST
    FIELD(stress_cell),
#endif
    FIELD(player_enabled),FIELD(player_x),FIELD(player_y),
    FIELD(player_direction),FIELD(player_health),FIELD(player_px),FIELD(player_py),
    FIELD(player_treasure),FIELD(player_keys),FIELD(player_bombs),FIELD(player_transition),
    FIELD(player_rank),FIELD(player_notice),FIELD(player_exit),FIELD(player_class),FIELD(room_frames),FIELD(exit_next),
    FIELD(player_moves),FIELD(player_pose),FIELD(shots),FIELD(player_attack),FIELD(player_teleport),
    FIELD(player_invulnerable),FIELD(player_dirty),FIELD(player_firing),FIELD(door_group),FIELD(door_cursor),
    FIELD(bomb_cursor),FIELD(bomb_held),FIELD(bomb_class),FIELD(other),
    FIELD(dead_players),FIELD(player_count),FIELD(s240_x),FIELD(s240_y),FIELD(gauntlet_level_request),FIELD(health_clock),FIELD(arrival_health_due),FIELD(game_frame),
    FIELD(password_key),
    FIELD(player_upgrades),
    FIELD(player_repellent),FIELD(player_repellent_time),FIELD(player_effects),
    #if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
    FIELD(save_pending),
#endif
    FIELD(monster_animation_phase),FIELD(monster_animation_clock)
#undef FIELD
};
#if !GAUNTLET_TAS_COMPAT
/* A label in the same input section follows the variable-length field table.
 * Keep optional password/stress fields without another assembly count. */
static const u8 state_fields_end[0] STATE_FIELD_STORAGE={};
_Static_assert(sizeof(state_fields)>0 && sizeof(state_fields)<256,"Assembly state table cursor bound");
_Static_assert(sizeof(other)==37,"Assembly snapshot context length");
asm(".global state_fields, state_fields_end");
extern void StateCopy(u8 load);
#else
static void __attribute__((optimize("tree-ter"))) StateCopy(u8 load){
    u16 a=(u16)120000UL;
    for(u8 i=0;i<sizeof(state_fields)/sizeof(state_fields[0]);++i){
        u16 entry=pgm_read_word(state_fields+i);
        void *p=(void *)((entry&4095)+0x100);
        u8 n=(entry>>12)+1;if(n==16)n=sizeof(other);
        if(load)SpiRamReadInto(1,a,p,n);else SpiRamWriteFrom(1,a,p,n);a+=n;
    }
}
#endif
#undef STATE_FIELD_STORAGE
/* Tail entries avoid a redundant RET after the shared serializer returns. */
void __attribute__((naked)) MonstersSave(void){asm volatile("ldi r24,0\n\trjmp %x0" : : "i"(StateCopy) : "memory");}
void __attribute__((naked)) MonstersLoad(void){asm volatile("ldi r24,1\n\trjmp %x0" : : "i"(StateCopy) : "memory");}
/* All callers supply unit axis steps (-1, 0, +1).
 * The stationary actor direction is north. */
static u8 __attribute__((noinline)) Facing(s8 x,s8 y){
    static const u8 faces[9] PROGMEM={5,4,3,6,4,2,7,0,1};
    return pgm_read_byte(faces+(u8)(y*3+x+4));
}
static const s8 dx[8] PROGMEM={0,1,1,1,0,-1,-1,-1};
static const s8 dy[8] PROGMEM={1,1,0,-1,-1,-1,0,1};
asm(".global dx,dy");
/* NES $8fff/$95f7: retain the desired direction when all its probes
 * are free, otherwise choose the highest remaining cardinal bit. */
extern u8 ClearDirection(u8 free,u8 direction);
static inline __attribute__((always_inline)) void ReadBulk(u32 a,void *p,u16 n){SpiRamReadInto(a>>16,(u16)a,p,n);}
static inline __attribute__((always_inline)) void WriteBulk(u32 a,void *p,u16 n){SpiRamWriteFrom(a>>16,(u16)a,p,n);}
extern u8 s240_cache[];
#include "nes-cache.h"
static inline __attribute__((always_inline)) u8 *NesCached(u16 a){
    u8 page,offset;
    if(a<256){
        page=2;
        if(a<8)offset=a;
        else if(a>=0xc0)offset=a==0xdc?57:a-0xc0+48;
        else offset=a==0x5f?56:a-0x60+8;
    }
    else if(a<0x120){page=3;offset=a&31;}
    else {page=2*((a>>8)-3)+((a>>6)&1);offset=a&63;}
    return s240_cache+NES_CACHE_LINKS+(u16)page*256+offset;
}
/* Foreground assembly keeps dynamic cache accesses small without C call frames. */
#include "nes-cache.h"
typedef char NesCacheSpiLayout[(LEVEL_NES_RAM==NES_CACHE_SPI_BASE)?1:-1];
extern u8 NesReadSlow(u16 a);
extern void NesWriteSlow(u16 a,u8 value);
#define NesRead(a) (__builtin_constant_p(a)?*NesCached(a):NesReadSlow(a))
#define NesWrite(a,value) do {if(__builtin_constant_p(a)&&(a)<256)*NesCached(a)=(value);else NesWriteSlow(a,value);} while(0)
/* These arrays remain in one SPI bank even for the full u8 index range.
 * Keep offsets 16-bit instead of constructing a runtime 32-bit address. */
_Static_assert((u16)LEVEL_ACTORS+256UL*8<=65536UL,"Actor array crosses SPI bank");
_Static_assert((u16)FIREBALL_BASE+256UL*6<=65536UL,"Projectile array crosses SPI bank");
extern void Get(u8 i,Monster *m);
_Static_assert(LEVEL_OBJECT_KIND==15808UL,"Foreground kind lookup layout");
extern void Put(u8 i,Monster *m);
#if GAUNTLET_TAS_COMPAT
#define PutMotion Put
#else
/* Movement preserves kind: constructors/transforms/removal still use Put. */
extern void PutMotion(u8 i,Monster *m);
#endif
#include "lobber-tables.h"
static const u8 lobber_velocity[64] PROGMEM __attribute__((used));
_Static_assert(sizeof(lobber_velocity)==64,"Assembly lobber velocity table");
asm(".global lobber_velocity");
#if !GAUNTLET_TAS_COMPAT
asm(".global lobber_quadrant,lobber_aim_packed,lobber_range");
_Static_assert(sizeof(lobber_quadrant)==8 && sizeof(lobber_aim_packed)==50 && sizeof(lobber_range)==9,
    "Assembly lobber targeting tables");
#endif
/* Lobber shots retain the NES zero-page arrays in the existing SPI snapshot.
 * These addresses are outside NesCache's cached zero-page ranges. */
extern u8 LobRead(u8 a);
#if GAUNTLET_TAS_COMPAT
void __attribute__((noinline)) LobWrite(u8 a,u8 v){SpiRamWriteU8(LEVEL_NES_RAM>>16,(u16)LEVEL_NES_RAM+a,v);}
#else
extern void LobWrite(u8 a,u8 v);
#endif
/* FireballGet is in foreground.S; keep its packed layout/constants guarded. */
_Static_assert(FIREBALL_BASE==120160UL && FIREBALL_COUNT==6 && ENEMY_SHOT_COUNT==10 && LEVEL_NES_RAM==97088UL,
               "Assembly projectile storage layout");
_Static_assert(sizeof(Shot)==6 && offsetof(Shot,direction)==4 && offsetof(Shot,life)==5,
               "Assembly projectile record layout");
#if GAUNTLET_TAS_COMPAT
void __attribute__((noinline)) FireballPut(u8 slot,Shot *shot){
    if(slot<FIREBALL_COUNT)SpiRamWriteFrom(FIREBALL_BASE>>16,(u16)FIREBALL_BASE+slot*6,shot,6);
    else if(!shot->life){slot=ENEMY_SHOT_COUNT-1-slot;LobWrite(0x39+slot,128);LobWrite(0x2f+slot,128);}
}
#else
extern void FireballPut(u8 slot,Shot *shot);
#endif
extern void LobberAdvance(u8 slot);
extern u8 ContactAt(u8 x,u8 y,u8 skip);
void __attribute__((noinline)) Reveal(u8 object,u8 amount);
static u8 FireballContact(u8 object,u8 family) __attribute__((used));
asm(".global FireballContact");
#if !GAUNTLET_TAS_COMPAT
#if GAUNTLET_C_REFERENCE
static void Touch(u8 object) __attribute__((used));
#else
extern void Touch(u8 object);
#endif
static void CollectGhost(u8 object) __attribute__((used));
static void InitContents(u8 slot,u8 kind,u8 seed) __attribute__((used));
asm(".global Touch,CollectGhost,InitContents");
#endif
#include "dragon.inc"
extern u8 ProjectileTerrain(u8 x,u8 y);
extern u8 ProjectileInView(u8 x,u8 y);
#if !GAUNTLET_C_REFERENCE
extern void FireballsTick(u8 move);
#else
static void __attribute__((noinline,optimize("tree-ter"))) FireballsTick(u8 move){
#if GAUNTLET_DEADLINE_YIELD
    if(!move)render_enemy_shots=0;
#endif
    for(u8 i=0;i<ENEMY_SHOT_COUNT;++i){
        Shot s;FireballGet(i,&s);if(!s.life)continue;
        if(move){
            if(i>=FIREBALL_COUNT){LobberAdvance(ENEMY_SHOT_COUNT-1-i);continue;}
            if(s.direction&128){
                u8 head=s.direction&3;
                u16 sum=LobRead(0x25+i)+(LobRead(0x57+head)&252);
                LobWrite(0x25+i,sum);
                u8 v=LobRead(0x57+head)&3;s.x+=2*((s8)(v>=2?v|252:v)+(sum>>8));
                sum=LobRead(0x2f+i)+(LobRead(0x5b+head)&252);LobWrite(0x2f+i,sum);
                v=LobRead(0x5b+head)&3;s.y+=2*((s8)(v>=2?v|252:v)+(sum>>8));
            }else {s.x+=2*(s8)pgm_read_byte(dx+s.direction);s.y+=2*(s8)pgm_read_byte(dy+s.direction);}
            FireballPut(i,&s);continue;
        }
#if GAUNTLET_DEADLINE_YIELD
        /* Drawing alternates slot parity on this same monster tick. Keep
         * high lobs/grid intersections, but do not reserve an enemy render
         * batch for the parity that deliberately stays invisible. */
        if(!((i^monster_tick)&1))render_enemy_shots=1;
#endif
        /* NES $b0ef: lobbed shots only collide during their final six ticks. */
        if(i>=FIREBALL_COUNT&&LobRead(0x39+ENEMY_SHOT_COUNT-1-i)>=6)continue;
        u8 blocked=1;
        /* NES $b0f7-$b113 clips against the actor viewport before the grid
         * gate. Independent-camera co-op retains its world-wide shots. */
        if(s.x<512&&s.y<480&&(player_count!=1||
           ((u8)((s.x>>1)-NesRead(0x5f)-2)<126&&
            (u8)((s.y>>1)-NesRead(0x61)-2)<110))){
            /* NES $b11f skips enemy-shot collision at 16-pixel grid
             * intersections, then probes again on the next update. */
            if(!(((s.x>>1)|(s.y>>1))&7))continue;
            blocked=ProjectileTerrain(s.x>>1,s.y>>1);
        }
        if(!blocked){
            u8 object=ContactAt(s.x>>1,s.y>>1,s.life);
            /* NES $b140/$b17f: another demon absorbs its family's shot. */
            if(object)blocked=FireballContact(object,NesRead(0x400+s.life-1));
        }
        if(blocked)s.life=0;
        for(u8 who=0;who<player_count&&s.life;++who){
#if !GAUNTLET_TAS_COMPAT
            /* Reject a distant remote player before exchanging the full
             * context. This is the same byte-wide X test used below. */
            if(who&&(u8)((s.x>>1)-(other.px>>1))>8)continue;
#endif
            if(who)PlayerSwap();
            /* NES $a4f4-$a50e probes integer half-pixel coordinates,
             * including offset eight on both axes (the far sprite edge). */
            if(player_health&&(u8)((s.x>>1)-(player_px>>1))<=8&&
               (u8)((s.y>>1)-(player_py>>1))<=8){
                if(!player_invulnerable&&!(player_effects[0]&32)){
                    /* NES $b2d9: only armour bit5 selects the upgraded row. */
                    static const u8 shot_damage[32] PROGMEM={4,3,5,4,3,2,4,3,6,4,7,6,4,3,6,4,12,10,15,13,9,7,12,10,19,16,23,21,15,13,19,17}; /* NES $9f2e */
                    u8 kind=NesRead(0x400+s.life-1);
                    u8 family=kind==26?16:kind==27?24:kind==21?8:0;
                    u8 damage=pgm_read_byte(shot_damage+family+player_class+((player_upgrades&32)>>3));
                    player_health=player_health>damage?player_health-damage:0;
                    GAME_METRIC(player_dirty=1);GAME_METRIC(++player_hits);GameHurtVoice(player_health);GameSound(SFX_HIT);
                }
                s.life=0;
            }
            if(who)PlayerSwap();
        }
        FireballPut(i,&s);
    }
}
#endif
_Static_assert(LEVEL_OCCUPANCY==92224UL,"Foreground occupancy layout");
extern void Occupy(u8 x,u8 y,u8 value);
/* Original object chains and free stack remain in the captured RAM region. */
/* Sprite descriptors have been restored before MonstersTick. Borrow only
 * bytes 0..99 of each sprite-cache row; HUD pixels begin at byte104. */
extern u8 s240_cache[];
/* Kinds are read on demand; other accesses use the documented cached ranges.
 * Static-object X is immutable; moving actors keep X in native records. */
extern u8 ObjectX(u8 slot);
_Static_assert(LEVEL_ACTORS==96064UL&&LEVEL_NES_RAM==97088UL,"Foreground object layout");
extern u8 MovingX(u8 slot,u8 kind);
asm(".global ObjectX");
extern u8 TerrainAt(u8 x,u8 y);
/* The same inclusive corner probes and destructible-wall exception in ASM. */
extern u8 ProjectileTerrain(u8 x,u8 y);
/* NES $a9ba: probe actor anchors around the perimeter, not the drawn
 * 2x2 occupancy footprint. Terrain exists only at even metatile anchors. */
extern u8 MoveMask(u8 x,u8 y,u8 self);
typedef char NesCacheBank[(LEVEL_NES_RAM>>16)==1?1:-1];
/* Same transfer order and cache gaps; implemented with the SPI assembly ABI. */
extern void NesCache(u8 load);
static void __attribute__((noinline,used)) QueueDraw(void){NesWrite(0x6e,(NesRead(0x6e)+1)&15);}
asm(".global QueueDraw");
extern void ObjectUnlink(u8 slot,u8 x);
/* Assembly preserves the same two ordered NesWriteSlow operations. */
extern void ObjectInsert(u8 slot,u8 x);
extern void PlayerRelink(u8 who);
extern void ObjectFree(u8 slot,u8 x);
#if GAUNTLET_STRESS_TEST
static u8 FreeSlot(void){
    u8 slot=NesRead(0x65);
    if(slot>=128)return 255;
    u8 next=NesRead(0x380+slot);
    /* NES generation retains the final free record. */
    if(next>=128)return 255;
    NesWrite(0x65,next);return slot;
}
static u8 Spawn(u8 x,u8 y,u8 kind,u8 hp){
    x&=63;
    if(y>=128)y+=60;else if(y>=60)y-=60;
    /* NES $a8e1 probes one terrain cell and its object column. A full
     * 16px occupancy box incorrectly rejects adjacent half-tile actors. */
    if(TerrainAt(x,y))return 0;
    for(u8 object=NesRead(0x100+(x>>1));object<128;object=NesRead(0x380+object))
        if((u8)(NesRead(0x500+object)-y*4+4)<12)return 0;
    u8 slot=FreeSlot();if(slot==255)return 0;
    Monster m={x,y,kind,0,hp,1|monster_animation_phase,16};
    Put(slot,&m);ObjectInsert(slot,x);QueueDraw();Occupy(x,y,slot+1);LevelMonster(x,y,kind,0);
    ++monster_active;GAME_METRIC(++monster_spawns);
    GAME_METRIC(if(monster_active>monster_peak)monster_peak=monster_active);
    return 1;
}
#endif
#if GAUNTLET_TAS_COMPAT || GAUNTLET_C_REFERENCE
static void __attribute__((noinline,used)) Remove(u8 slot,Monster *m){
    if(m->kind==27)DragonRemove(slot);
    ObjectFree(slot,m->x);
    Occupy(m->x,m->y,0);
    if(m->kind>=0x1c){
        /* Destroyed generators must not be resurrected by later restoration. */
        u8 floor[2]={0,0};
        for(u8 y=0;y<2;++y){
            u16 cell=(u16)(m->y+y)*64+m->x;
            Write1((u16)LEVEL_BASE_MAP+cell,floor,2);Write1((u16)LEVEL_BASE_ATTR+cell,floor,2);
        }
    }
    LevelRestore(m->x,m->y);
    m->kind=0;Put(slot,m);--monster_active;
}
#else
_Static_assert(offsetof(Monster,kind)==2 && sizeof(Monster)==8 &&
    LEVEL_BASE_MAP==80704UL && LEVEL_BASE_ATTR==84544UL,"Assembly removal layout");
extern void Remove(u8 slot,Monster *m);
#endif
/* NES $80de: generator kind is family base plus remaining strength (1..3).
 * The same strength is copied to the generated enemy by $9ae2/$9b04. */
extern u8 GeneratorFamily(u8 kind);
#if GAUNTLET_TAS_COMPAT
static void Damage(u8 slot,Monster *m,u8 amount){
    if(m->kind==27&&!DragonDamage(slot))return;
    if(m->kind==3||m->kind==24)return; /* Push blocks and Death ignore weapon damage. */
    if(m->kind!=26&&(m->kind==22?m->hp&127:m->hp)>amount){
        m->hp-=amount;
        if(((m->kind>=0x1c&&m->kind<=0x24)||(m->kind>=40&&m->kind<=45))){
            m->kind=0x1c+GeneratorFamily(m->kind)*3+m->hp-1;
            LevelObject(m->x,m->y,m->kind);QueueDraw();
        }
        Put(slot,m);
    }else {Remove(slot,m);GAME_METRIC(++player_kills);}
}
#else
_Static_assert(offsetof(Monster,kind)==2 && offsetof(Monster,hp)==4,"Assembly damage layout");
extern void Damage(u8 slot,Monster *m,u8 amount);
#endif
#include "projectile-impact.inc"
/* NES $b140/$8003: family immunity absorbs the shot; other enemies
 * and generators take one damage ($9fae), then the shot disappears. */
static u8 FireballContact(u8 object,u8 family){
    u8 kind=NesRead(0x400+object-1);
    if(kind==family)return !!(ShotFlags(kind)&1);
    return ProjectileImpact(object,1,0,2)!=0;
}
static void GhostContact(u8 slot,Monster *m){
    if(!player_health||player_firing)return;
    /* NES $8360/$9f66: equipment ORs into class; strength scales damage. */
    if(!player_invulnerable&&!(player_effects[0]&32)){
        GameHurtVoice(player_health);
        u8 damage=pgm_read_byte(&hero_ghost[(player_upgrades>>3|player_class)&7])*(m->hp>3?3:m->hp);
        player_health=player_health>damage?player_health-damage:0;
        GAME_METRIC(player_dirty=1);GAME_METRIC(++player_hits);GameSound(SFX_HIT);
    }
    Remove(slot,m);GAME_METRIC(++monster_contacts);interaction_work=1;
}
static void __attribute__((noinline,used)) BumpMonster(u8 owner){
    if(interaction_work)return;
    Monster m;Get(owner-1,&m);if(!m.kind)return;
    if(player_attack||player_firing)return;
    /* NES $8c4f/$8b80: nine stages; PlayerTick halves them with speed gear. */
    player_attack=18;GAME_METRIC(++player_attacks);
    if(m.kind==3){
        /* NES $8c45: pushing arms the block for the shared actor scan. */
        m.hp=player_direction;m.due=0;Put(owner-1,&m);interaction_work=1;return;
    }
    /* NES $8c8d/$8c90 still arms the dagger recovery, but an invisible
     * enemy takes no melee damage and produces no impact sound/redraw. */
    if(m.kind>=0x12&&m.kind<0x1c&&(m.hp&128))return;
    /* Solo contact inherits $73=$80 from the center probe. NES $8167
     * indexes $a6/$ac with it, wrapping to $26/$2c: projectile directions,
     * not hero stats. A lobber shot can therefore change melee damage. */
    u8 melee_class=player_class|((player_upgrades&16)>>2);
#if GAUNTLET_TAS_COMPAT
    /* NES-BUG-001: emulate the wrapped selector only in comparison builds. */
    if(player_count==1)melee_class=(LobRead(0x26)|((LobRead(0x2c)&16)>>2))&7;
#endif
    u8 amount=pgm_read_byte(hero_melee+melee_class);
    /* $8180's LSR supplies SBC's carry; preserve all eight table rows. */
    if(m.kind>=0x1c)amount=pgm_read_byte(hero_melee_generator+melee_class)+
        !(game_frame&pgm_read_byte(hero_melee_phase+melee_class));
    GameSound(SFX_HIT);
    /* NES $81b0/$81d2: odd hero rows do not redraw/downgrade a surviving
     * generator. This explicit class table is retained in both modes. */
    if(m.kind>=28&&m.kind<=45&&(melee_class&1)&&m.hp>amount){
        m.hp-=amount;Put(owner-1,&m);
    }else Damage(owner-1,&m,amount);
    interaction_work=1;
}
/* NES $9a15/$bc28 potion results: zero kills, a negative byte subtracts
 * health, and a positive kind transforms a generator. Keep the activating
 * class and viewport latched until the bounded sweep finishes. */
/* Potion effects and actor dispatch share the assembly actor path. */
/* Same generator probes and constructor, sharing one local Monster record. */
extern void Generate(u8 slot,Monster *m);
/* NES $9732 wrapped signed-byte distance, or tile-distance fallback. */
extern u8 NearTarget(const Monster *m);
#if !GAUNTLET_TAS_COMPAT
extern u8 DemonFire(u8 owner,Monster *m,u8 direction);
#else
static u8 __attribute__((noinline)) DemonFire(u8 owner,Monster *m,u8 direction){
    /* NES $9187/$8ed6: fire at range >=32 half-pixels, when aligned
     * within -4..3 half-pixels of an axis or a 45-degree diagonal.
     * This is an alignment test, not a random firing cooldown. */
    if(m->kind==0x14){
        s8 x=m->x*4-(player_px>>1),y=m->y*4-(player_py>>1);
        u8 ax=x<0?-x:x,ay=y<0?-y:y;
        if((u8)(ax+ay)>=32&&((direction&1)?(u8)(ay-ax+4)<8:((u8)(x+4)<8||(u8)(y+4)<8))){
            for(s8 i=DEMON_FIREBALL_COUNT-1;i>=0;--i){
                Shot s;FireballGet(i,&s);if(s.life)continue;
                s.x=(u16)m->x*8+8;s.y=(u16)m->y*8+8;s.direction=direction;s.life=owner+1;
#if GAUNTLET_TAS_COMPAT
                LobWrite(0x29+i,direction); /* NES-BUG-001 alias source. */
#endif
                FireballPut(i,&s);break;
            }
            return 1;
        }
    }
    return 0;
}
#endif
#include "effects.inc"
#if GAUNTLET_C_REFERENCE
#include "slime.inc"
#else
extern void Slime(u8 slot,Monster *m);
#endif
static void Teleporter(u8 slot,Monster *m) __attribute__((used));
#include "teleporter.inc"
asm(".global Teleporter");
/* NES $923a: approach at long range, retreat inside the throwing ring,
 * and allocate one of four independent lobbed shots when a trajectory fits. */
#if GAUNTLET_TAS_COMPAT
static u8 Lobber(u8 slot,Monster *m,u8 desired,u8 free){
    s8 rx=(player_px>>1)-m->x*4,ry=(player_py>>1)-m->y*4;
    u8 ax=rx<0?-rx:rx,ay=ry<0?-ry:ry;
    if(ax<42&&ay<42){
        /* $a0a7 uses unsigned subtraction/borrow, unlike pursuit's signed
         * wrapped distances. A target across the world seam cannot be lobbed. */
        u8 x=player_px>>1,y=player_py>>1,mx=m->x*4,my=m->y*4;
        u8 tx=x>=mx?x-mx:mx-x,ty=y>=my?y-my:my-y;
        u8 aim=128;
        if(tx<40&&ty<40)aim=pgm_read_byte(lobber_aim+(ty>>2)*10+(tx>>2));
        if(!(aim&128)){
            u8 quadrant=(x>=mx)*2+(y>=my),base=pgm_read_byte(lobber_quadrant+quadrant);
            if(!(base&128))aim=base-aim;
            aim=(aim|pgm_read_byte(lobber_quadrant+4+quadrant))&31;
            for(s8 i=3;i>=0;--i)if(LobRead(0x39+i)&128){
                LobWrite(0x39+i,67);LobWrite(0x57+i,0);LobWrite(0x5b+i,0);
                LobWrite(0x43+i,mx);LobWrite(0x4d+i,my);LobWrite(0x2f+i,slot);LobWrite(0x25+i,aim);
                m->due=60;break;
            }
            m->direction=aim>>2;QueueDraw();return 8;
        }
        if((ax>>2)<9){
            u8 ring=pgm_read_byte(lobber_range+(ax>>2));
            if((ay&252)==ring){m->direction=desired;QueueDraw();return 8;}
            if((ay&252)<ring)desired^=4;
        }
    }
    u8 direction=ClearDirection(free,desired);
    if(direction<8)QueueDraw();
    return direction;
}
#else
extern u8 Lobber(u8 slot,Monster *m,u8 desired,u8 free);
#endif
#if GAUNTLET_TAS_COMPAT || GAUNTLET_C_REFERENCE || GAUNTLET_STRESS_TEST
static void MonsterDraw(Monster *m){
    LevelMonster(m->x,m->y,m->kind,m->direction);
    m->flags=(m->flags&251)|monster_animation_phase;
}
static void __attribute__((noinline,used,optimize("tree-ter"))) Move(u8 slot,Monster *m){
    if(m->kind==27){Dragon(slot,m);return;}
    if(m->kind==25){Slime(slot,m);return;}
    if(m->kind==26){Teleporter(slot,m);return;}
    u8 direction;
    if(m->kind==3){
        /* NES $8fd3/$94f6: stored direction, then idle state8 and255 ticks.
         * Even initial state8 dispatches direction0 when its timer is zero. */
        direction=m->hp&7;m->hp=8;m->due=255;goto obstruction;
    }
    if(m->kind!=24&&m->kind!=21)QueueDraw(); /* Lobbers enqueue only when drawing. */
    u8 flags;flags=NesRead(0xc6);
    m->due=m->kind==24?6:((flags&(GameBit(m->kind==23?1:m->kind-0x12)))?6:18);
    /* NES $9732 ignores axis differences below four half-pixels. Use the
     * player's position, not a tile-floor comparison with an asymmetric gap. */
#if !GAUNTLET_C_REFERENCE && !GAUNTLET_STRESS_TEST
    direction=Pursuit(slot,m,0);
#else
    s8 rx=(player_px>>1)-m->x*4,ry=(player_py>>1)-m->y*4;
    s8 sx=rx>=4?1:rx<=-4?-1:0,sy=ry>=4?1:ry<=-4?-1:0;
    if(GAUNTLET_STRESS_TEST&&!player_enabled){
        sx=m->x<player_x?1:m->x>player_x?-1:0;
        sy=m->y<player_y?1:m->y>player_y?-1:0;
    }
    /* NES $9814 chooses up when both axes fall inside the four-half-pixel
     * dead zone. That direction still goes through the obstruction test. */
    direction=EffectDirection(slot,m->kind,Facing(sx,sy));
    /* NES $9702: reverse the selected pursuit direction, including the
     * dead-zone default, before demon alignment and obstruction tests. */
    if(player_repellent)direction=(direction+4)&7;
#endif
    if(DemonFire(slot,m,direction))goto stationary;
obstruction:;
    u8 free=MoveMask(m->x,m->y,slot);
    if(m->kind==21){direction=Lobber(slot,m,direction,free);goto displacement;}
    direction=ClearDirection(free,direction);
    if(m->kind==3){if(direction<8)QueueDraw();goto displacement;}
    if(m->kind!=0x12&&(direction<8||m->kind==24||m->kind==22)&&NearTarget(m)){
        if(m->kind==22)m->hp&=127;
        if(m->kind==24){
            if(!m->hp){Remove(slot,m);return;}
            --m->hp;m->due=16;
        }
        if(!player_enabled){Remove(slot,m);GAME_METRIC(++monster_contacts);return;}
        if(player_health&&!player_invulnerable&&!(player_effects[0]&32)){
            /* NES $9f4e selects strength, hero and armour for melee.
             * Sorcerers add five; Death has its separate fixed damage. */
            u8 damage=4;
            if(m->kind!=24){
                damage=SpiRamReadU8(0,LEVEL_ARMOUR_DAMAGE+(m->hp-1)*8+((player_upgrades>>3|player_class)&7));
                if(m->kind==22)damage+=5;
                if(m->kind==23)damage*=2; /* $9143: strong grunts double the armour-table result. */
            }
            player_health=player_health>damage?player_health-damage:0;
            GAME_METRIC(player_dirty=1);GAME_METRIC(++player_hits);GAME_METRIC(++monster_contacts);
            GameHurtVoice(player_health);
            GameSound(SFX_HIT);
        }
        goto stationary;
    }
displacement:
    if(direction<8){
        static const u8 exposed[8] PROGMEM={3,7,5,13,12,14,10,11};
        ObjectUnlink(slot,m->x);Occupy(m->x,m->y,0);
        if(m->kind==22)LevelRestore(m->x,m->y);
        else LevelRestorePart(m->x,m->y,pgm_read_byte(exposed+direction));
        m->x=(m->x+(s8)pgm_read_byte(dx+direction))&63;m->y+=(s8)pgm_read_byte(dy+direction);
        ObjectInsert(slot,m->x);m->direction=direction;m->flags=(m->flags&252)|1;Occupy(m->x,m->y,slot+1);
        /* NES $9367: moving sorcerers toggle invisibility from slot/frame phase. */
        if(m->kind==22){m->hp^=((slot*8^game_frame)<<1)&128;if(m->hp&128)m->flags&=254;}
        if(m->flags&1)MonsterDraw(m);GAME_METRIC(++monster_moves);
        PutMotion(slot,m);return;
    }
stationary:
    if(m->kind==22||!(m->flags&1)||
       (m->kind>=18&&m->kind<=23&&((m->flags^monster_animation_phase)&4))){
        if(m->kind==22)m->hp&=127;
        MonsterDraw(m);m->flags|=1;
    }
    PutMotion(slot,m);
    return;
}
#else
extern void Move(u8 slot,Monster *m);
#endif
/* Same wrapped target, edge clamps, and three one-pixel steps in assembly. */
extern void CameraUpdate(u8 smooth);
/* Cold resets share StateCopy's twelve-bit SRAM address/length encoding. */
#define CLEAR_FIELD(x) ((u16)&x-0x100+(u16)(sizeof(x)-1)*4096)
extern void ClearFields(const u16 *fields,u8 count);
static const u16 monsters_clear[] PROGMEM __attribute__((used))={CLEAR_FIELD(dragon_scene),CLEAR_FIELD(monster_animation_phase),CLEAR_FIELD(monster_stress),CLEAR_FIELD(monster_active),CLEAR_FIELD(monster_work),CLEAR_FIELD(monster_tick),CLEAR_FIELD(player_exit),CLEAR_FIELD(player_notice),CLEAR_FIELD(reveal_pending),CLEAR_FIELD(player_teleport),CLEAR_FIELD(other.teleport),CLEAR_FIELD(player_moves),CLEAR_FIELD(door_group),CLEAR_FIELD(door_cursor),CLEAR_FIELD(player_direction),CLEAR_FIELD(player_attack),CLEAR_FIELD(player_invulnerable),CLEAR_FIELD(player_dirty),CLEAR_FIELD(player_firing),CLEAR_FIELD(player_pose),CLEAR_FIELD(shots),CLEAR_FIELD(previous),
#if GAUNTLET_DIAGNOSTICS
CLEAR_FIELD(monster_spawns),CLEAR_FIELD(monster_moves),CLEAR_FIELD(monster_contacts),CLEAR_FIELD(monster_tiles),CLEAR_FIELD(monster_tiles_peak),CLEAR_FIELD(monster_peak),CLEAR_FIELD(player_attacks),CLEAR_FIELD(player_kills),CLEAR_FIELD(player_hits),CLEAR_FIELD(player_shots),CLEAR_FIELD(player_doors),CLEAR_FIELD(shot_hits)
#endif
    };
static const u16 monsters_clear_other[] PROGMEM __attribute__((used))={CLEAR_FIELD(other.exit),CLEAR_FIELD(other.notice),
            CLEAR_FIELD(other.cx),CLEAR_FIELD(other.cy),CLEAR_FIELD(other.attack),CLEAR_FIELD(other.invulnerable),
            CLEAR_FIELD(other.moves),CLEAR_FIELD(other.pose),CLEAR_FIELD(other.held),CLEAR_FIELD(other.firing)};
static const u16 monsters_clear_new[] PROGMEM __attribute__((used))={(u16)&player_treasure-0x100+3U*4096,CLEAR_FIELD(player_rank),CLEAR_FIELD(player_upgrades),(u16)&player_repellent-0x100+5U*4096};
static const u16 monsters_clear_idle[] PROGMEM __attribute__((used))={(u16)&other.repellent-0x100+5U*4096};
asm(".global monsters_clear,monsters_clear_other,monsters_clear_new,monsters_clear_idle");
_Static_assert(sizeof(monsters_clear)/2==22+12*GAUNTLET_DIAGNOSTICS && sizeof(monsters_clear_other)/2==10 && offsetof(__typeof__(other),repellent)==31 && sizeof(other)==37,"Assembly init tables");
#if GAUNTLET_TAS_COMPAT || GAUNTLET_C_REFERENCE || GAUNTLET_STRESS_TEST || GAUNTLET_PASSWORDS
void __attribute__((optimize("no-tree-ter"))) MonstersInit(void){
    ClearFields(monsters_clear,sizeof(monsters_clear)/2);
    NesCache(1);
    monster_animation_clock=SpiRamReadU8(0,11823);
    monster_cursor=127;
    NesWrite(0x86,0);NesWrite(0x87,0);NesWrite(0x6e,0);NesWrite(0x6f,0);NesWrite(4,0);
    
    
    if(!player_transition){
        game_frame=GetVsyncCounter();health_clock=59;
        for(u8 who=0;who<player_count;++who){
            if(who)PlayerSwap();
            player_health=GAUNTLET_TEST_PRESET?9999:HeroHealth(player_class,0);
            player_keys=0;player_bombs=PLAYER_TEST_BOMBS;player_treasure=0;
            player_rank=0;player_upgrades=0;player_repellent=player_repellent_time=0;
            memset(player_effects,0,4);
            if(who)PlayerSwap();
        }
        if(player_count==1){other.repellent=other.repellent_time=0;memset(other.effects,0,4);}
    }
    /* NES $9835 follows results and room loading. A due boundary drain
     * therefore applies after any refill and after exit protection ends. */
    if(player_transition&&arrival_health_due){
        if(player_health)--player_health;
        if(player_count==2&&other.health)--other.health;
    }
    arrival_health_due=0;
    if(player_count==2){
        other.px=(u16)player_x*8;other.py=(u16)player_y*8;other.x=player_x;other.y=player_y;
        ClearFields(monsters_clear_other,sizeof(monsters_clear_other)/2);
    }
    u8 room;room=NesRead(0xc4);room_frames=room&0x10?30*60:0;
    
#if GAUNTLET_PASSWORDS
    if(!player_transition)for(u8 i=0;i<16;++i)SpiRamWriteU8(1,(u16)PASSWORD_SPI+i,0);
#endif
    player_effects[0]&=~4;other.effects[0]&=~4;
    player_transition=0;dead_players=(!player_health)|((player_count==2&&!other.health)<<1);
#if GAUNTLET_TAS_COMPAT || GAUNTLET_C_REFERENCE
    u8 empty[6]={0};Write(SACK_BASE,empty,6);Write1((u16)SACK_BASE+6,empty,6);Write(120236UL,empty,3);
    for(u8 i=0;i<FIREBALL_COUNT;++i)SpiRamWriteFrom(FIREBALL_BASE>>16,(u16)FIREBALL_BASE+i*6,empty,6);
#else
    extern void SpiClear1(u16 address,u8 count);
    SpiClear1((u16)SACK_BASE,15);
    SpiClear1((u16)FIREBALL_BASE,FIREBALL_COUNT*6);
#endif
#if GAUNTLET_DEADLINE_YIELD
    render_enemy_shots=0;
#endif
    
    player_px=(u16)player_x*8;player_py=(u16)player_y*8;
    if(player_enabled){
        CameraUpdate(0);
        other.cx=s240_x;other.cy=s240_y;
    }
    
    
    if(gauntlet_level==99)for(u8 i=0;i<4;++i)LobWrite(0x39+i,128);
    
    if(GAUNTLET_STRESS_TEST)marker_x=255;if(GAUNTLET_STRESS_TEST)stress_cell=0;bomb_cursor=128;
#if !GAUNTLET_TAS_COMPAT
    monster_active=SpiRamReadU8(0,11817);
    plate_present=SpiRamReadU8(0,11832);
#else
    Monster m;
#if !GAUNTLET_TAS_COMPAT
    plate_present=0;
#endif
    for(u8 i=0;i<128;++i){Get(i,&m);if(m.kind){++monster_active;}
#if !GAUNTLET_TAS_COMPAT
        u8 kind=NesRead(0x400+i);if((u8)(kind-10)<3)plate_present=1;
#endif
    }
#endif
    GAME_METRIC(monster_peak=monster_active);
    NesCache(0);
}
#endif
/* Source NES object kinds: $35 key, $2e/$30 treasure (1/5 units),
 * $0d/$0e doors. The immutable source arrays supply coordinates and kind;
 * the reserved SPI lookup is cleared when an object is collected. */
#if GAUNTLET_TAS_COMPAT
static void EraseObject(u8 slot){
    u8 x,y,zero[2]={0,0};
    if(slot<2){Read1((u16)SACK_BASE+slot*6,&x,1);Read1((u16)SACK_BASE+slot*6+1,&y,1);}
    else {x=ObjectX(slot);y=NesRead(0x500+slot);x>>=2;y>>=2;}
    u8 kind;Read0((u16)LEVEL_OBJECT_KIND+slot,&kind,1);
    if(kind==4||kind==5||(kind>=7&&kind<=9))LevelWallRemoved(x,y);
    for(u8 r=0;r<2;++r){
        u16 cell=(u16)(y+r)*64+x;
        Write0((u16)LEVEL_INTERACTION+cell,zero,2);Write1((u16)LEVEL_BLOCKED+cell,zero,2);
        Write1((u16)LEVEL_BASE_MAP+cell,zero,2);Write1((u16)LEVEL_BASE_ATTR+cell,zero,2);
    }
    if(slot>=2)ObjectFree(slot,x);
    Write0((u16)LEVEL_OBJECT_KIND+slot,zero,1);
    Write0((u16)LEVEL_DOOR_GROUP+slot,zero,1);LevelRestore(x,y);
    /* NES $ad56 completes adjacent-wall redraws before actor dispatch. */
    if(kind==4||kind==5||(kind>=7&&kind<=9))
        while(LevelWallTick())QueueDraw();
    interaction_work=1;
}
#else
_Static_assert(SACK_BASE==120224UL && LEVEL_INTERACTION==11840UL && LEVEL_BLOCKED==88384UL &&
    LEVEL_BASE_MAP==80704UL && LEVEL_BASE_ATTR==84544UL && LEVEL_OBJECT_KIND==15808UL &&
    LEVEL_DOOR_GROUP==15680UL,"Assembly object removal layout");
asm(".global interaction_work");
extern void EraseObject(u8 slot);
#endif
#if GAUNTLET_TAS_COMPAT
static void __attribute__((noinline)) EraseDoor(u8 slot){EraseObject(slot);GAME_METRIC(++player_doors);}
#else
extern void EraseDoor(u8 slot);
asm(".global door_cursor,door_group");
#endif
/* NES $9b22/$9b28: search up, right, down, left, continuing the
 * same search when finding the second end of a newly opened door. */
#if GAUNTLET_TAS_COMPAT
static u8 __attribute__((optimize("tree-ter"))) DoorNeighbor(u8 slot,u8 *direction){
    static const s8 dx[4] PROGMEM={-8,0,8,0};
    static const s8 dy[4] PROGMEM={0,8,0,-8};
    while(*direction){
        u8 d=--*direction;
        u8 x=(u8)(ObjectX(slot)+(s8)pgm_read_byte(dx+d))>>2;
        u8 y=(u8)(NesRead(0x500+slot)+(s8)pgm_read_byte(dy+d))>>2;
        if(!((x|y)&1)&&TerrainAt(x,y))continue;
        for(u8 n=NesRead(0x100+(x>>1));n<128;n=NesRead(0x380+n)){
            if(n<2||(NesRead(0x500+n)>>2)!=y)continue;
            u8 kind=NesRead(0x400+n);
            if((MovingX(n,kind)>>2)!=x)continue;
            if(kind==13||kind==14)return n;
            break;
        }
    }
    return 128;
}
#else
extern u8 DoorNeighbor(u8 slot,u8 *direction);
#endif
#if GAUNTLET_TAS_COMPAT
static void __attribute__((optimize("tree-ter"))) OpenKeyDoors(void){
    u8 *ends=NesCached(0x6b);
    for(u8 i=0;i<2;++i){
        u8 slot=ends[i];
        if(slot>=128)continue;
        if(slot==ends[i^1]){if(i)ends[i]=128;continue;}
        EraseDoor(slot);
        u8 direction=4;ends[i]=DoorNeighbor(slot,&direction);
    }
}
static void __attribute__((optimize("tree-ter"))) OpenNextDoor(void){
    if((u8)(NesRead(0x6e)-NesRead(0x6f))>=5)return;
    /* NES $ae61: follow $0580 links, beginning at the trigger-chain head.
     * Slot order changes wall redraws and therefore actor scheduling. */
    if(door_cursor<128){
        u8 slot=door_cursor;
        door_cursor=SpiRamReadU8(1,(u16)LEVEL_NES_RAM+0x580+slot);
        EraseDoor(slot);
    }
    if(door_cursor>=128)door_group=0;
}
#else
extern void OpenKeyDoors(void);
extern void OpenNextDoor(void);
#endif
/* NES $c7d8/$c83e: preserve character/rank caps, including debug builds. */
extern u16 HealthLimit(void);
#if GAUNTLET_PASSWORDS
#include "password.inc"
#endif
#if GAUNTLET_TAS_COMPAT || GAUNTLET_PASSWORDS
u8 PlayerResults(u8 pending){
    /* NES $875f-$876d refills only escaped players ($a6 & $60 == $40),
     * using the character/rank maximum at $c81e, even when Start skips
     * the animated count-up. A treasure-room timeout grants no refill. */
    u8 remaining=0;
    for(u8 who=0;who<player_count;++who){
        u8 mask=who+1; /* The two player bits are 1 and 2. */
        if(who)PlayerSwap();
        if(!pending){
#if GAUNTLET_PASSWORDS
            Password(who);
#endif
            if(player_exit)player_health=HealthLimit();
        }else if(pending&mask){
            /* NES $86d0-$86fc tests the high byte of health-minus-cap,
             * then counts one point per frame. Completion is latched by
             * the caller, including the original 16-bit wrap case. */
            if((u16)(player_health-HealthLimit())>=256&&
               (!player_exit||++player_health))remaining|=mask;
        }
        if(who)PlayerSwap();
    }
    return remaining;
}
#else
extern u8 PlayerResults(u8 pending);
#endif
static void RankUp(void){
    u8 rank=0;u16 threshold=50;
    while(rank<8&&player_treasure>=threshold){++rank;threshold<<=1;}
    if(rank>player_rank){
        u16 previous_limit=HealthLimit();player_rank=rank;GAME_METRIC(player_dirty=1);
        /* $c61a/$8773 opens the rank screen after the actor scan. Flush
         * simulation scratch before the stats renderer borrows its cache. */
        NesCache(0);RankScreen(previous_limit);NesCache(1);
        NesWrite(0x6e,0);NesWrite(0x6f,0);
        if(player_attack&128)player_attack=0;
    }
}
#if GAUNTLET_TAS_COMPAT || GAUNTLET_C_REFERENCE
static void __attribute__((optimize("tree-ter"))) Touch(u8 object){
    if(!object||interaction_work)return;
    u8 slot=object-1,kind=SpiRamReadU8(0,(u16)LEVEL_OBJECT_KIND+slot);
    if(kind==0x4a&&slot<2){
        Sack sack;Read1((u16)SACK_BASE+slot*6,&sack,6);
        player_upgrades|=SpiRamReadU8(1,(u16)SACK_UPGRADES+slot);
        player_keys+=sack.keys;if(player_keys>10)player_keys=10;
        player_bombs+=sack.bombs;if(player_bombs>10)player_bombs=10;
        player_treasure+=sack.treasure;
        EraseObject(slot);memset(&sack,0,6);Write1((u16)SACK_BASE+slot*6,&sack,6);GameSound(SFX_TREASURE);
        return;
    }
    u8 effect=EffectPickup(kind);
    if(effect){kind=effect;goto consume;}
    if(kind==0x4b){
        /* NES $82bf: the special sprite pickup grants shot-power equipment. */
        player_upgrades|=1;kind=SFX_EQUIPMENT;goto consume;
    }else if(kind>=0x40&&kind<0x46){
        /* NES $82c6/$82d3: all six permanent equipment pickups OR their
         * corresponding bit, including duplicates. $46 is separate. */
        player_upgrades|=GameBit(kind-0x40);kind=SFX_EQUIPMENT;goto consume;
    }else if(kind==1){
        /* $8335 loads 120 ticks; $867d then spends one dispatch clearing
         * stun before movement resumes. Bit 7 separates this from melee. */
        player_attack=128+121;kind=SFX_STUN;goto consume;
    }else if(kind==0x35){if(player_keys<10)++player_keys;kind=SFX_KEY;goto consume;}
    else if(kind==0x2e||kind==0x30){
        player_treasure+=kind==0x30?5:1;EraseObject(slot);
        GameSound(SFX_TREASURE);
    }else if(kind==0x33||kind==0x34){
        if(player_bombs<10)++player_bombs;kind=SFX_POTION;goto consume;
    }else if(kind==0x31||kind==0x32){
        u8 amount=SpiRamReadU8(0,(u16)LEVEL_OBJECT_STATE+slot);
        /* NES $8f36 adds the food value, then clamps to character/rank max. */
        u16 limit=HealthLimit();player_health=player_health+amount>limit?limit:player_health+amount;
        kind=SFX_FOOD;goto consume;
    }else if(kind==16||kind==17){
        u8 next=gauntlet_level<99?gauntlet_level+1:254;
        if(kind==17)next=SpiRamReadU8(0,(u16)LEVEL_OBJECT_STATE+slot)&127;
        if(next<100||next==254){
            u8 x,y;x=ObjectX(slot);y=NesRead(0x500+slot);
            /* NES $85fd copies integer half-pixels but preserves the starting fraction. */
            player_px=(u16)x*2+(collect_fraction&1);player_py=(u16)y*2+(collect_fraction>>1);player_x=player_px>>3;player_y=player_py>>3;
            player_exit=1;player_transition=60;exit_next=next;memset(shots,0,sizeof(shots));
            interaction_work=1;GameSound(SFX_EXIT);
        }
    }else if((kind==13||kind==14)&&player_keys){
        u8 direction=4;
        NesWrite(0x6b,DoorNeighbor(slot,&direction));
        NesWrite(0x6c,DoorNeighbor(slot,&direction));
        --player_keys;EraseDoor(slot);GameSound(SFX_DOOR);
    }else if(kind>=10&&kind<=12&&!door_group){
        door_group=SpiRamReadU8(0,(u16)LEVEL_DOOR_GROUP+slot);
        if(door_group){
            door_cursor=NesRead(0x5c+kind);
            /* NES $85bb unlinks without freeing or redrawing the trigger. */
            ObjectUnlink(slot,ObjectX(slot)>>2);GameSound(SFX_DOOR);
        }
    }
    return;
consume:
    /* Non-treasure pickups share removal and sound dispatch. */
    EraseObject(slot);if(kind!=255)GameSound(kind);
}
#else
_Static_assert(SACK_BASE==120224UL && SACK_UPGRADES==120212UL &&
    SFX_EQUIPMENT==17&&SFX_STUN==36&&SFX_KEY==26&&SFX_POTION==15&&
    SFX_TREASURE==22&&SFX_FOOD==52&&SFX_EXIT==34&&SFX_DOOR==28,
    "Assembly pickup storage and sounds");
#endif
#if GAUNTLET_TAS_COMPAT || GAUNTLET_C_REFERENCE
u8 __attribute__((noinline)) Walkover(u8 kind){
    /* NES $876c: stun floors do not obstruct the leading collision edge;
     * activation belongs to the starting-center pickup pass. Doors cease
     * obstructing movement while carrying a key;
     * $834a opens the group only when the player's center enters it. */
    /* MSB-first passability bits include equipment $40..$46: their $bbdc
     * flags are $2a, with neither the solid bit nor the locked-door bit.
     * Keeping the shift byte-sized also fits the application flash limit. */
    /* $36..$3b and $3e..$3f also have $20 flags: they do not obstruct
     * movement, even when the interaction map marks their footprint. */
    /* Kind 26 has $0e attributes: projectiles hit it, players pass through. */
    static const u8 pass[10] PROGMEM={64,56,192,32,0,2,255,243,254,48};
    if(kind>=80)return 0;
    if(kind==13||kind==14)return player_keys;
    u8 bits=pgm_read_byte(pass+(kind>>3));bits<<=kind&7;
    return bits&128;
}
#else
extern u8 Walkover(u8 kind);
#endif
static void __attribute__((noinline,optimize("tree-ter"))) CollectGhost(u8 object){
    Monster m;Get(object-1,&m);GhostContact(object-1,&m);
}
#if GAUNTLET_C_REFERENCE
/* Seven original special-sprite slots, reused after removal. */
static void SpecialRegister(u8 slot,u8 kind){
    if(kind!=25&&kind!=27&&kind!=75)return;
    u8 count=SpiRamReadU8(0,11824),i;
    for(i=0;i<count;++i){
        u8 prior=SpiRamReadU8(0,11825+i);
        if(prior==slot)return;
        u8 k=NesRead(0x400+prior);
        if(k!=25&&k!=27&&k!=75)break;
    }
    if(i==7)return;
    SpiRamWriteU8(0,11825+i,slot);
    if(i==count)SpiRamWriteU8(0,11824,count+1);
}
/* Shared NES $8116 initialization for chests and hidden wall contents. */
static void PlaceContents(u8 slot,u8 kind,u8 state,u8 initialize){
    SpecialRegister(slot,kind);
#if !GAUNTLET_TAS_COMPAT
    if((u8)(kind-10)<3)plate_present=1;
#endif
    u8 x=ObjectX(slot)>>2,y=NesRead(0x500+slot)>>2,object=slot+1;
    u8 live=kind==3||(kind>=18&&kind<=26)||
        (kind>=28&&kind<=45);
    u8 floor=(kind>=10&&kind<=12)||(kind>=54&&kind<=59)||kind==62||kind==63||kind==71;
    for(u8 r=0;r<2;++r)for(u8 c=0;c<2;++c){
        u16 cell=(u16)(y+r)*64+((x+c)&63);
        SpiRamWriteU8(1,(u16)LEVEL_BLOCKED+cell,!live&&!floor);
        SpiRamWriteU8(0,(u16)LEVEL_INTERACTION+cell,live?0:object);
    }
    LevelObject(x,y,(live&&kind<28)||kind==75?0:kind);
    if(live&&initialize){
        Monster m={x,y,kind,kind==25?8:0,state,kind!=26,NesRead(0x600+slot)};
        Put(slot,&m);Occupy(x,y,object);
        ++monster_active;GAME_METRIC(if(monster_active>monster_peak)monster_peak=monster_active);
    }
    if(live&&kind<28&&kind!=26)LevelMonster(x,y,kind,SpiRamReadU8(1,(u16)LEVEL_ACTORS+(u16)slot*8+3));
}
#else
extern void PlaceContents(u8 slot,u8 kind,u8 state,u8 initialize);
#endif
#if !GAUNTLET_C_REFERENCE
extern u8 Initial(u8 i);
#endif
static void InitContents(u8 slot,u8 kind,u8 seed){
    /* $8116 retains X for static contents: player index for a chest,
     * allocated slot for a hidden wall. Preserve even unused state bytes. */
#if GAUNTLET_C_REFERENCE
    static const u8 initial[128] PROGMEM={3,3,3,3,3,3,32,8,1,100,1,2,3,1,2,3,1,2,3,1,2,3,1,2,3,1,2,3,18,18,18,19,19,19,20,20,20,21,21,21,22,22,22,23,23,23,4,3,5,4,3,2,4,3,6,4,7,6,4,3,6,4,12,10,15,13,9,7,12,10,19,16,23,21,15,13,19,17,4,4,5,4,4,3,4,4,6,5,7,6,6,5,6,6,8,7,10,9,7,6,9,8,8,7,10,9,7,6,9,8,16,14,20,18,14,12,18,16,24,21,30,27,21,18,27,24,4,3};
#define Initial(i) pgm_read_byte(initial+(i))

#endif
    u8 x=ObjectX(slot)>>2,state=Initial(seed);
    if(kind&128){state=kind;kind=17;}
    else if(kind>=10&&kind<=12){
        state=NesRead(0x5c+kind);
        if(state&128)kind=0;
        else {
            SpiRamWriteU8(0,(u16)LEVEL_DOOR_GROUP+slot,SpiRamReadU8(0,(u16)LEVEL_DOOR_GROUP+state));
            NesWrite(0x5c+kind,slot);
        }
    }else if(kind==49||kind==50)state=100;
    else if(kind>=18&&kind<46){
        state=Initial(kind-18);
    }
    if(!kind){EraseObject(slot);return;}
    SpiRamWriteU8(0,(u16)LEVEL_OBJECT_KIND+slot,kind);NesWrite(0x400+slot,kind);
    SpiRamWriteU8(0,(u16)LEVEL_OBJECT_STATE+slot,state);
    SpiRamWriteU8(1,(u16)LEVEL_NES_RAM+0x580+slot,state);
    ObjectUnlink(slot,x);ObjectInsert(slot,x);
    PlaceContents(slot,kind,state,1);
    QueueDraw();interaction_work=1;
}
/* A chest reuses its record; a hidden wall allocates a separate record. */
#if GAUNTLET_TAS_COMPAT
static void __attribute__((noinline,used)) BumpObject(u8 object){
    u8 slot=object-1,kind=SpiRamReadU8(0,(u16)LEVEL_OBJECT_KIND+slot);
    if(kind!=47){Touch(object);return;}
    if(interaction_work||player_attack||player_firing)return;
    player_attack=18;GAME_METRIC(++player_attacks);
    if(!player_keys)return;
    --player_keys;
    InitContents(slot,SpiRamReadU8(0,(u16)LEVEL_OBJECT_STATE+slot),0);
}
#else
_Static_assert(LEVEL_OBJECT_KIND==15808UL && LEVEL_OBJECT_STATE==15936UL && LEVEL_INTERACTION==11840UL,
    "Assembly interaction layout");
extern void BumpObject(u8 object);
#endif
/* NES $a4db: current column before previous, list order within each.
 * Inclusive half-pixel bounds include the far edge; keys are half width. */
extern u8 ContactAt(u8 x,u8 y,u8 skip);
#include "teleport.inc"
#if GAUNTLET_TAS_COMPAT
static void __attribute__((noinline)) CollectAt(u8 x,u8 y){
    u8 object=ContactAt(x,y,0);
    if(object){
        if(NesRead(0x400+object-1)==0x12)CollectGhost(object);
        else Touch(object);
        return;
    }
    /* Native player sacks are not members of the NES object lists. */
    x=SpiRamReadU8(LEVEL_INTERACTION>>16,(u16)LEVEL_INTERACTION+(u16)(y>>2)*64+(x>>2));
    if(x<=2)Touch(x); /* Touch also rejects the empty-cell sentinel zero. */

}
#else
extern void CollectAt(u8 x,u8 y);
#endif
/* Return the obstruction before dispatching interactions. This keeps the
 * SPI scan buffers off the stack during melee, speech and tile restoration. */
/* All row sources live entirely in SPI bank one. Share that constant setup
 * instead of carrying a 32-bit base through every small row read. */
typedef char WorldRowBank[(LEVEL_BASE_MAP>>16)==1&&(LEVEL_BASE_ATTR>>16)==1&&
    (LEVEL_BLOCKED>>16)==1&&LEVEL_BLOCKED+3840<=131072UL?1:-1];
/* Implemented in actor-probes.S using the documented SPI register contract. */
extern void ReadWorldRow(u16 base,u16 cell,u8 *dst,u8 n);
/* NES clipped actor footprint. Existing overlaps have negative clearance
 * and do not block movement after an enemy steps alongside the player. */
extern u8 ActorOverlap(const u8 *pos,u16 x,u16 y);
/* NES $8a8f/$8ac8: each diagonal has two clearance components.
 * The Y component wins a tie; objects retain column-list order within
 * each component. A wall object can therefore precede a nearby monster. */
extern u8 DiagonalClearance(s16 a,s16 b);
extern u16 DiagonalTarget(s8 dx,s8 dy);
_Static_assert(LEVEL_BLOCKED==88384UL&&LEVEL_INTERACTION==11840UL&&
    LEVEL_OBJECT_KIND==15808UL&&LEVEL_NES_RAM==97088UL,
    "Assembly player-obstruction layout");
extern u16 PlayerObstruction(s16 x,s16 y);

/* Pure clearance calls use PlayerObstruction directly. The only touching
 * call ignores the result, so assembly can tail-dispatch its interaction. */
extern void PlayerBumpAt(s16 x,s16 y);
/* NES $8bbb tries the two adjacent diagonals when a cardinal direction
 * has zero clearance. Use diagonal speed, not cardinal-speed side nudges. */
asm(".global hero_diagonal");
_Static_assert(sizeof(hero_diagonal)==8,"Update assembly corridor speed lookup");
extern u8 PlayerGuide(s8 x,s8 y);
void __attribute__((noinline)) Reveal(u8 object,u8 amount){
    u8 slot=object-1,kind,state;
    kind=SpiRamReadU8(0,(u16)LEVEL_OBJECT_KIND+slot);if(kind!=4&&kind!=5)return;
    state=SpiRamReadU8(0,(u16)LEVEL_OBJECT_STATE+slot);
    if(kind==4){
        if(reveal_pending==object){
            /* $ad56 calls $c94c directly: the wall tile was already drawn
             * by the shot. Only adjacent walls add queue entries here. */
            EraseObject(slot);NesWrite(0x6e,(NesRead(0x6e)-1)&15);
            if(state){
                u8 child=state-1,contents=NesRead(0x400+child);
                if(contents)PlaceContents(child,contents,0,0);
            }
            return;
        }
        /* $8003 allocates even the final free record, unlike generators.
         * Keep the old wall solid until the next world update. */
        u8 child=NesRead(0x65);
        if(child>=128||reveal_pending)return;
        u8 x=ObjectX(slot),y=NesRead(0x500+slot),saved=0;
        if(state){
            NesWrite(0x65,NesRead(0x380+child));
            NesWrite(0x380+child,128);
            SpiRamWriteU8(1,(u16)LEVEL_NES_RAM+0x480+child,x);
            NesWrite(0x500+child,y);
            InitContents(child,state,child);saved=NesRead(0x400+child)?child+1:0;
        }else {LevelObject(x>>2,y>>2,0);QueueDraw();}
        for(u8 r=0;r<2;++r)for(u8 c=0;c<2;++c){
            u16 cell=(u16)((y>>2)+r)*64+(((x>>2)+c)&63);
            SpiRamWriteU8(1,(u16)LEVEL_BLOCKED+cell,1);
            SpiRamWriteU8(0,(u16)LEVEL_INTERACTION+cell,object);
        }
        /* Native-only pending child ID; the NES mirror keeps its $80 flag. */
        SpiRamWriteU8(0,(u16)LEVEL_OBJECT_STATE+slot,saved);
        SpiRamWriteU8(1,(u16)LEVEL_NES_RAM+0x580+slot,128);
        reveal_pending=object;interaction_work=1;GameSound(SFX_HIT);return;
    }
    if(state<=amount&&reveal_pending!=object){reveal_pending=object;return;}
    if(state>amount){state-=amount;Write0((u16)LEVEL_OBJECT_STATE+slot,&state,1);interaction_work=1;}
    else EraseObject(slot);
    GameSound(SFX_HIT);
}
/* NES projectile coordinates advance in half-pixels (two display pixels).
 * Test the resulting center once, including the hero-specific grid gate. */
#include "ricochet.inc"
#if GAUNTLET_C_REFERENCE
#include "shots-tick.inc"
#else
extern u8 ShotsTick(void);
#endif

/* A death is latched once, even while the corpse waits for a world-edit slot.
 * Sacks share the normal object lookup and are included in UART snapshots. */
#if GAUNTLET_TAS_COMPAT || GAUNTLET_C_REFERENCE
static void PlayerDeath(u8 who){
    Sack sack;Read1((u16)SACK_BASE+who*6,&sack,6);
    u8 kind;Read0((u16)LEVEL_OBJECT_KIND+who,&kind,1);
    if(kind!=0x4a){
        /* Nearest 16px floor cell keeps the sack out of corridor walls. */
        u8 x=((player_px+8)>>4)*2,y=((player_py+8)>>4)*2;
        if(x>62)x=62;if(y>58)y=58;
        sack.x=x;sack.y=y;
        u8 row[2]={who+1,who+1},blocked[2]={1,1};kind=0x4a;
        Write0((u16)LEVEL_OBJECT_KIND+who,&kind,1);
        for(u8 r=0;r<2;++r){
            u16 cell=(u16)(y+r)*64+x;
            Write0((u16)LEVEL_INTERACTION+cell,row,2);Write1((u16)LEVEL_BLOCKED+cell,blocked,2);
        }
        LevelObject(x,y,kind);
    }
    sack.keys+=player_keys;if(sack.keys>10)sack.keys=10;
    sack.bombs+=player_bombs;if(sack.bombs>10)sack.bombs=10;
    sack.treasure+=player_treasure;
    Write1((u16)SACK_BASE+who*6,&sack,6);
    SpiRamWriteU8(1,(u16)SACK_UPGRADES+who,player_upgrades);
    player_keys=player_bombs=0;player_treasure=0;player_attack=0;
    memset(player_effects,0,4);player_repellent=player_repellent_time=player_upgrades=0;
    dead_players|=GameBit(who);interaction_work=1;GameSound(SFX_DEATH);
}
#else
extern void PlayerDeath(u8 who);
#endif
asm(".global PlayerObstruction, DiagonalTarget, Walkover, BumpMonster, BumpObject, interaction_work, player_attack");
extern void PlayerAxis(s8 x,s8 y,u8 speed,u8 guide,u8 prior_work);
#include "player-motion.inc"
#if GAUNTLET_TAS_COMPAT || GAUNTLET_DIAGNOSTICS || GAUNTLET_C_REFERENCE
static void __attribute__((optimize("tree-ter"))) PlayerTick(u16 buttons,u8 who){
    /* NES $81d6 tests the starting center before movement and melee.
     * Keep pickup redraw work separate from that independent dispatch. */
    u8 collect_x=(player_px>>1)+4,collect_y=(player_py>>1)+4;
    collect_fraction=(player_px&1)|((player_py&1)<<1);
    u8 prior_work=interaction_work,pickup_work=0;
    u8 bomb=!!(buttons&(BTN_B|BTN_X)),bomb_pressed=bomb&&!bomb_held;
    bomb_held=bomb;
    player_firing=!!(buttons&BTN_A);
    if(player_notice&&!--player_notice)GAME_METRIC(player_dirty=1);
    if(player_invulnerable&&!--player_invulnerable)GAME_METRIC(player_dirty=1);
    if(!player_teleport&&player_attack){
        if(--player_attack==128)player_attack=0;
        /* NES $8b80: one update per melee stage with speed equipment,
         * two without. Stun uses its independent, unscaled countdown. */
        if(player_attack&&player_attack<128&&(player_upgrades&4))--player_attack;
    }
    if(!player_health&&!(dead_players&(GameBit(who)))){
        if(!interaction_work)PlayerDeath(who);
        return;
    }
    if((buttons&BTN_START)&&!player_health){dead_players&=~(GameBit(who));player_health=HealthLimit();player_invulnerable=60;GAME_METRIC(player_dirty=1);}
    if(player_health&&TeleportTick(buttons,who))goto player_view;
    /* NES $81d6/$85fd enters exits before the movement dispatch. In
     * particular, do not overwrite the suspended actor-scan cursor in
     * $75 or relink the player via a movement that the NES never ran. */
    if(player_health&&!interaction_work){
        u8 object=ContactAt(collect_x,collect_y,0);
        u8 kind=object?NesRead(0x400+object-1):0;
        /* $81d6 consumes ordinary pickups before the movement/melee pass.
         * Their redraw must not suppress that pass's independent attack. */
        if(kind>=0x2e){
            Touch(object);pickup_work=interaction_work;interaction_work=0;
        }
        /* $8335 sets the stun mode before the movement dispatch. */
        if(kind==1){Touch(object);goto player_view;}
        if(object&&(kind&254)==16){
            Touch(object);
            if(player_exit)goto player_view;
        }
    }
    if(player_health){
        if(bomb_pressed&&player_bombs&&bomb_cursor==128){
            --player_bombs;bomb_cursor=0;bomb_class=player_class|((player_upgrades&8)>>1);NesWrite(4,64|player_class|(player_upgrades&8));NesWrite(0x86,0);
            GameSound(SFX_BOMB);
        }
        s8 x=!!(buttons&BTN_RIGHT)-!!(buttons&BTN_LEFT);
        s8 y=!!(buttons&BTN_DOWN)-!!(buttons&BTN_UP);
        if((x||y)&&(player_effects[0]&64)&&!(game_frame&24)){
            u8 d=(Facing(x,y)^((u8)game_frame>>5))&7;
            x=(s8)pgm_read_byte(dx+d);y=(s8)pgm_read_byte(dy+d);
        }
        /* A queued door/wall redraw consumes world work, not movement.
         * Stop only when this move itself starts a new interaction. Touch
         * and BumpMonster still defer additional edits when work is busy. */
        /* NES base melee cooldown is two ticks: the contact tick and one
         * recovery tick. A successful move below replaces the old dagger
         * state, as $8cd9 does, so the next contact can start a new attack. */
        /* NES $869f/$8da1: potion takes priority over movement and fire,
         * even when empty, held, or waiting for an active sweep. */
        if((x||y)&&!bomb&&!(player_attack&128)&&!player_firing){
            u16 movement=PlayerMotion(x,y,who,prior_work);x=movement;y=movement>>8;
        }
        /* NES $8da2 has one projectile per player and no repeat cooldown.
         * Fire holds position; a freed projectile can be born next tick. */
        if(!bomb&&!player_transition&&!interaction_work&&(buttons&BTN_A)&&!(player_attack&128)){
            Shot *shot=shots+who;
            if(!shot->life){
                /* NES $8dc7: a newly launched shot replaces melee state.
                 * An existing projectile leaves that state unchanged. */
                player_attack=0;
                if(player_effects[3])--player_effects[3];else player_effects[0]&=~16;
                if(x||y)player_direction=Facing(x,y);
                u8 i=who;
                LobWrite(0x1d+i,0);
                *shot=(Shot){player_px+6,player_py+6,player_direction,64};
                GAME_METRIC(++player_attacks);GAME_METRIC(++player_shots);GameSound(SFX_SHOT);
            }
        }
    }

    if(player_health&&!interaction_work&&!pickup_work)CollectAt(collect_x,collect_y);
player_view:
    interaction_work|=pickup_work;
    player_pose=player_teleport?255:player_exit?14:(player_attack>6&&player_attack<128?16:((player_moves/8)&1)*8)+player_direction;
    if((player_effects[0]&1)&&!(game_frame&1))player_pose=255;
    GAME_METRIC(player_dirty=0); /* HUD values are compared when drawing; position is cosmetic. */
    CameraUpdate(1);
}
#else
extern void PlayerTick(u16 buttons,u8 who);
#if GAUNTLET_TAS_COMPAT || GAUNTLET_C_REFERENCE
static void PlayerDeath(u8 who) __attribute__((used));
#endif
static u8 TeleportTick(u16 buttons,u8 who) __attribute__((used));
asm(".global PlayerDeath,TeleportTick,collect_fraction,bomb_cursor,bomb_class,dead_players");
#endif
#define ScanRead(a) NesRead(a)
/* Scan scratch is flushed after the update; it needs no SPI write-through. */
#define ScanWrite(a,value) do {if(__builtin_constant_p(a)&&(a)<256)*NesCached(a)=(value);else NesWrite(a,value);} while(0)
/* NES $9038: the dragon tail is two adjacent 16x16 background objects.
 * Its animation byte is not a native Monster HP byte or a cached $0500 byte. */
extern void DragonTail(u8 slot);
extern void NativeActor(u8 entry,u8 slot);
#define ScanCall(entry,slot) do {if((entry)==0x9038)DragonTail(slot);else if((entry)==0x8fc0||(entry)==0x9aab||(entry)==0x9a15)NativeActor((entry)==0x9a15?2:(entry)==0x9aab?1:0,(slot));} while(0)
#include "actor_scan.h"
static void ActorTick(void){
    u8 side=player_count==2?NesRead(0x87):0;
#if !GAUNTLET_TAS_COMPAT
    /* Keep the bounded actor sweep near the survivor rather than spending
     * alternating sweeps around a dead hero's sack. Neither changes when
     * both heroes are alive, including an in-progress column sweep. */
    if(player_count==2){
        if(!player_health)side=1;
        else if(!other.health)side=0;
    }
    extern void ActorViewport(u8 side);
    ActorViewport(side);
#else
    if(side)PlayerSwap();
    s16 x=(s16)(player_px>>1)-61,y=(s16)(player_py>>1)-61;
    if(!(NesRead(0xc4)&32)){if(x<0)x=0;if(x>136)x=136;}
    if(y<0)y=0;if(y>113)y=113;
    if(!player_enabled){x=s240_x>>1;y=s240_y>>1;}
    NesWrite(0x5f,x);NesWrite(0x61,y);
    if(side)PlayerSwap();
#endif
    asm volatile(".global gauntlet_actor_scan_begin\ngauntlet_actor_scan_begin:" ::: "memory");
    if(monster_work_limit)NesActorScan();
    monster_cursor=NesRead(0x75);
    if(!(NesRead(4)&64))bomb_cursor=128;
    if(!NesRead(0x86))NesWrite(0x87,side^1);
    /* Saturating global cooldowns, including off-screen actors ($9824). */
    extern void ActorTimers(void);
    ActorTimers();
}
#if !GAUNTLET_TAS_COMPAT
asm(".global health_clock,arrival_health_due,player_dirty");
_Static_assert(sizeof(other)==37 && offsetof(__typeof__(other),health)==4 &&
               offsetof(__typeof__(other),dirty)==22 && offsetof(__typeof__(other),exit)==27 &&
               offsetof(__typeof__(other),teleport)==30 && offsetof(__typeof__(other),repellent)==31 &&
               offsetof(__typeof__(other),repellent_time)==32,"Assembly health-clock player layout");
extern void HealthTick(u8 elapsed_frames);
#else
static void __attribute__((noinline,noclone)) HealthTick(u8 elapsed_frames){
    /* NES $9835-$988b drains active heroes at zero, without hit immunity or
     * hit SFX. $8172 (NMI bank 0) then decrements without wrapping below zero.
     * One native lockstep update is one frame; transport/loading waits do not
     * run this clock. The TAS harness supplies recorded lag-frame intervals.
     * $983d also skips heroes in either teleport phase ($0f & $1e).
     * Their shared clock still resets and advances; only the drain is skipped. */
    if(!health_clock){
        if(player_transition==1&&gauntlet_level_request<100)arrival_health_due=1;
        else {
            if(player_health&&!player_exit&&!player_teleport){--player_health;GAME_METRIC(player_dirty=1);}
            if(player_count==2&&other.health&&!other.exit&&!other.teleport){--other.health;GAME_METRIC(other.dirty=1);}
        }
        health_clock=60;
        if(player_repellent_time)--player_repellent_time;
        if(other.repellent_time)--other.repellent_time;
    }
    if(!(game_frame&7)){
        if(!player_repellent_time)player_repellent=0;
        if(!other.repellent_time)other.repellent=0;
    }
    game_frame+=elapsed_frames;
    u8 tail=NesRead(0x6f),head=NesRead(0x6e);
    while(elapsed_frames--){
        if(!--monster_animation_clock){monster_animation_clock=10;monster_animation_phase^=4;}
        tail=(tail+NesQueueDrainCount((head-tail)&15,health_clock))&15;
        if(health_clock)--health_clock;
    }
    NesWrite(0x6f,tail);
#if GAUNTLET_TAS_COMPAT
    /* The replay inspects the SPI mirror at the health/NMI boundary.
     * Gameplay's following projectile passes use the authoritative cache;
     * their final NesCache(0) commits this state and their own changes. */
    NesCache(0);
#endif
}
#endif
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
extern void DragonDefeatTick(void);
#else
static void DragonDefeatTick(void){
    if(!dragon_scene){
        if(gauntlet_level!=99||interaction_work)return;
        u8 first=DragonRead(0x80);
        if((first&64)||!(first&DragonRead(0x81)&DragonRead(0x82)&128))return;
        DragonWrite(0x80,192);DragonWrite(0x8a,0);dragon_scene=1;
        GameAudioStart();GameSound(SFX_BOMB);return;
    }
    if(dragon_scene<=DRAGON_EXPLOSION_FIELDS){
        u8 time=dragon_scene++;
        if(time<DRAGON_EXPLOSION_FIELDS&&(SpiRamReadU8(1,(u16)SPECIAL_BANK+441+(time>>3))&GameBit(time&7)))GameSound(SFX_BOMB);
        return;
    }
    NesCache(1); /* Explosion pixels borrowed the actor cache. */
    u8 slot=DragonRead(0x8a);
    while(slot<128){
        u8 kind=NesRead(0x400+slot++);
        if(kind==60||kind==72){
            if(kind==72)LevelObject((ObjectX(slot-1)>>2)-2,NesRead(0x500+slot-1)>>2,0);
            EraseObject(slot-1);break;
        }
    }
    DragonWrite(0x8a,slot);NesCache(0);
    if(slot==128){dragon_scene=0;GameAudioStart();GameSound(SFX_BOMB);}
}
#endif
void __attribute__((optimize("Os","no-tree-ter"))) MonstersTick(u16 buttons){
    if(dragon_scene){DragonDefeatTick();return;}
    if(player_enabled){
        if(player_health&&(buttons&BTN_START)&&!(previous&BTN_START)){
            /* NES reloads the room after its status screen, clearing $0600.
             * Do this in the shared simulation so UART peers agree exactly. */
            if(monster_paused==1){
                if(player_attack&128)player_attack=0;
                PlayerSwap();if(player_attack&128)player_attack=0;PlayerSwap();
            }
            monster_paused=!monster_paused;
        }
    }else if((buttons&BTN_B)&&!(previous&BTN_B))monster_paused=!monster_paused;
    if(GAUNTLET_STRESS_TEST&&(buttons&BTN_SELECT)&&!(buttons&(BTN_LEFT|BTN_RIGHT|BTN_UP|BTN_DOWN|BTN_START))&&!(previous&BTN_SELECT))monster_stress^=1;
    previous=buttons;GAME_METRIC(monster_tiles=0);monster_work=0;
    if(monster_paused)return;
    NesCache(GAUNTLET_TAS_COMPAT?1:2);++monster_tick;interaction_work=0;
    if(player_transition){
        /* NES decrements both in $861b and the shared $9824 timer pass. */
        if(player_transition<=2){player_transition=1;gauntlet_level_request=exit_next;}
        else player_transition-=2;
        u8 second=!player_exit;if(second)PlayerSwap();
        player_pose=8+(((player_transition-1)>>2)&7);
        if(second)PlayerSwap();
        /* NES keeps scanning actors and moving shots during the exit
         * animation while player control remains in exit handling. */
        goto world_update;
    }
    if(room_frames&&!--room_frames){
        player_transition=1;gauntlet_level_request=gauntlet_level<99?gauntlet_level+1:0;NesCache(0);return;
    }
    if(player_enabled)PlayerTick(buttons,0);
    if(player_enabled&&player_count==2&&!player_transition){
        PlayerSwap();PlayerTick(player2_buttons,1);PlayerSwap();
    }
world_update:
    if(player_enabled){
        /* NES $8003/$85ca defers wall removal until after the next player
         * update, before actors. Projectile collision itself runs later. */
        if(reveal_pending&&!player_transition&&!interaction_work){Reveal(reveal_pending,255);reveal_pending=0;}
        FireballsTick(1);
    }
    if(door_group)OpenNextDoor();
    OpenKeyDoors();
    if(!interaction_work&&LevelWallTick())interaction_work=1;
    /* Free-camera stress mode reuses the otherwise inactive hero coordinates. */
    if(GAUNTLET_STRESS_TEST&&!player_enabled){player_x=((s240_x+112)&511)>>3;player_y=(s240_y+88)>>3;}
    if(GAUNTLET_STRESS_TEST&&!player_enabled&&(marker_x!=player_x||marker_y!=player_y)){
        if(marker_x!=255)LevelMarker(marker_x,marker_y,0);
        marker_x=player_x;marker_y=player_y;
    }
    ActorTick();
    DragonDefeatTick();
    /* Cosmetic plate blink; no scheduler, collision or trigger state changes.
     * Visit each slot once per half-period instead of stamping every plate
     * together. Level ten's six simultaneous stamps exceeded the deadline. */
    {
#if !GAUNTLET_TAS_COMPAT
        if(plate_present)
        for(u8 slot=2+(game_frame&15);slot<128;slot+=16){
            u8 kind=NesRead(0x400+slot);
            if(kind>=10&&kind<=12)LevelFloorFlash(ObjectX(slot)>>2,NesRead(0x500+slot)>>2,kind,!(game_frame&16));
        }
#endif
    }
    if(GAUNTLET_STRESS_TEST&&monster_stress&&monster_active<96&&(!player_enabled||monster_work<3)){
        /* One extra creation per frame, in a bounded 15x12 viewport lattice. */
        u8 x=(s240_x>>3)+2*(stress_cell%15),y=(s240_y>>3)+2*(stress_cell/15);
        stress_cell=(stress_cell+1)%180;
        if(x<=62&&y<=58)Spawn(x,y,0x12+(monster_tick&1),3);
    }
    /* Preserve the free-camera marker benchmark when player mode is disabled. */
    if(GAUNTLET_STRESS_TEST&&!player_enabled)LevelMarker(marker_x,marker_y,1);
    if(player_enabled)GAME_METRIC(player_dirty=0);
    if(player_enabled){
        for(u8 who=player_count;who;){
            --who;
#if !GAUNTLET_TAS_COMPAT
            if(who&&other.treasure<50)continue;
#endif
            if(who)PlayerSwap();RankUp();if(who)PlayerSwap();
        }
        EffectsClock();HealthTick(1);
        /* Collision follows actors and the health/NMI drawing drain. Keep
         * its stack frame separate from the modal rank screen's SD reads. */
        ShotsTick();FireballsTick(0);NesCache(0);
    }else NesCache(0);
    GAME_METRIC(if(monster_tiles>monster_tiles_peak)monster_tiles_peak=monster_tiles);
}
