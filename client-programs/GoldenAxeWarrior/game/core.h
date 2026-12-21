#ifndef GAW_CORE_H
#define GAW_CORE_H
#include <stdint.h>
#define GAME_ROOM_COUNT 42
#define GAME_NORTH_HOUSE 37
#define GAME_INTERIOR_PARENT(r) ((r)==GAME_NORTH_HOUSE?35:2)
#define GAME_ROOM_CAPACITY 48
/* Interiors share their village exploration fact; rooms 32/33 use bits
 * 6/7 and later rooms extend into the upper 16 bits of a 48-bit wire word. */
#define GAME_VISIT_INDEX(r) ((r)==GAME_NORTH_HOUSE?33:(r)>GAME_NORTH_HOUSE?(r)-3:(r)>=34?(r)-2:(r)>=32?(r)-26:GAME_INTERIOR(r)?2:(r))
#define GAME_VISIT(r) (UINT64_C(1)<<GAME_VISIT_INDEX(r))
#define GAME_VISITED_MASK ((UINT64_C(1)<<(GAME_ROOM_COUNT-3))-1)
#define GAME_FLY(k) ((k)==35||(k)==36)
#define GAME_ENEMIES 7
#define GAME_ENEMY_MASK ((1u<<GAME_ENEMIES)-1)
#define GAME_DEFEATED_BYTES ((GAME_ROOM_CAPACITY*GAME_ENEMIES+7)/8)
#define GAME_FLY_BYTES 10
#define GAME_STATUE_BYTES 3
#define GAME_RAM_TILES 30
#define GAME_DEATH_FRAMES 16
#define GAME_PLAYER_DEATH_FRAMES 90
#define GAME_APPEAR_FRAMES 48
#define GAME_LEAF_START_FRAMES 32
#define GAME_BURN_ROOM 16
#define GAME_STATUE_ROOM 25
#define GAME_CLEARING_ROOM 26
#define GAME_APPROACH_ROOM 28
#define GAME_STATUES(r) ((r)==GAME_STATUE_ROOM||(r)==GAME_APPROACH_ROOM)
#define GAME_BURN_CELLS 105
#define GAME_BURN_BYTES 14
#if defined(GAW_DUNGEON_PREVIEW) || defined(GAW_DUNGEON_COMBAT)
#define GAME_INTERIOR(r) 0
#else
#define GAME_INTERIOR(r) ((r)==6||(r)==7||(r)==GAME_NORTH_HOUSE)
#endif
enum { TALK_NORTH=1,TALK_SALUM,TALK_CRYSTALS,TALK_MONSTERS,TALK_LUCK,TALK_KING,
       TALK_INN,TALK_RESTED,TALK_SAVE,TALK_SAVED,TALK_SAVE_FAILED,TALK_SHOP,TALK_NEW_GAME,
       TALK_ITEMS,TALK_POOR,TALK_FULL,TALK_BOUGHT,TALK_FEATHER,TALK_EMPTY,TALK_OIL,TALK_KEYS,TALK_OUTDOORS,TALK_TITLE,TALK_PAID_INN,TALK_INN_POOR,TALK_APPLE,TALK_FULL_LIFE };
enum { UP=1, DOWN=2, LEFT=4, RIGHT=8, ATTACK=16, PAUSE=32, MAP=64, ITEMS=128 };
enum { SFX_AXE=1, SFX_HURT=2, SFX_KILL=4, SFX_PICKUP=8, SFX_BLOCK=16, SFX_DEATH=32 };
/* Original pickup actor IDs, also used in reliable co-op reward receipts. */
enum { LOOT_HORN=8,LOOT_HORNS=9,LOOT_HEALTH=10,LOOT_FULL_HEALTH=11,LOOT_MAGIC=12,LOOT_FREEZE=13,LOOT_KEY=14 };
typedef struct {
    int16_t x,y;
    uint8_t kind,hp,direction,stun,decision,drop;
    /* drop is a freeze timer while alive, and a pickup actor ID when dead. */
} Enemy;
typedef struct {
    int16_t x,y;
    uint8_t direction,life,kind,reflected;
} Projectile;
/* This section has one type-36 flyer. Its steering center uses 8.8 units;
 * the shared growing radius gives X=min(age,16), Y=min(age,12). */
typedef struct { uint16_t x,y;int16_t vx,vy;uint8_t phase,radius; } Fly;
/* Leaf charge packs remaining segments in the upper five bits. Type 51
 * instead packs its carried animation counter there; phase is the low 3. */
enum { ENEMY_CHOOSE, ENEMY_WALK, ENEMY_WINDUP, ENEMY_RECOVER, ENEMY_CHARGE, ENEMY_HIDDEN, ENEMY_RISE, ENEMY_SINK, ENEMY_DYING, ENEMY_APPEAR=10, ENEMY_LEAF_START };
typedef struct {
    int16_t x,y;
    Enemy enemies[GAME_ENEMIES];
    uint8_t room,direction,walk,steps,move_direction,attack,hit_mask;
    uint8_t health,invincible,coins,paused,previous,tick,sounds,room_changed;
    uint8_t defeated[GAME_DEFEATED_BYTES],random;
    uint8_t enemy_state[GAME_ENEMIES];
    Projectile projectiles[4];
    uint8_t attack_queued;
    uint8_t map_open,can_split;
    uint64_t visited;
    uint8_t dialog,save_requested;
    uint8_t keys,feather,oil,apple,menu,checkpoint;
    /* Network state is transient; quest facts are monotonic and saved. */
    uint16_t quests;
    uint8_t net_mode,peer_room,peer_x,peer_y,peer_pose,peer_attack;
    uint8_t generation[GAME_ENEMIES],shot_generation[4],attack_id;
    uint8_t title,title_mode,has_save,start_requested;
    uint8_t death_timer; /* Personal defeat presentation; never saved or shared. */
    uint8_t mana,burned[GAME_BURN_BYTES];
    Fly fly;
    uint8_t statues[2],statue_freeze; /* Independent firing and freeze timers. */
} Game;
static inline uint8_t game_shop_item(uint8_t room,uint8_t menu){
    return room==GAME_NORTH_HOUSE?(menu==0?3:menu==1?0:2):menu;
}
static inline uint8_t game_shop_price(uint8_t room,uint8_t item){
    return item==3?100:item==2?(room==GAME_NORTH_HOUSE?160:130):60;
}
/* AVR and the host harness use little-endian integers. Byte access avoids
 * software 64-bit shifts on the hot exploration/map paths. */
static inline uint8_t game_visited(const Game *g,uint8_t room){
    uint8_t bit=GAME_VISIT_INDEX(room);
    return (((const uint8_t *)&g->visited)[bit>>3]>>(bit&7))&1;
}
static inline void game_visit(Game *g,uint8_t room){
    uint8_t bit=GAME_VISIT_INDEX(room);
    ((uint8_t *)&g->visited)[bit>>3]|=1<<(bit&7);
}
/* Seven encounter flags per room; adjacent rooms can share a byte. */
static inline uint8_t game_defeated(const Game *g,uint8_t room){
    uint16_t bit=(uint16_t)room*GAME_ENEMIES;uint8_t byte=bit>>3,shift=bit&7;
    uint16_t value=g->defeated[byte];
    if(shift>8-GAME_ENEMIES)value|=(uint16_t)g->defeated[byte+1]<<8;
    return (value>>shift)&GAME_ENEMY_MASK;
}
static inline void game_set_defeated(Game *g,uint8_t room,uint8_t mask){
    uint16_t bit=(uint16_t)room*GAME_ENEMIES;uint8_t byte=bit>>3,shift=bit&7;mask&=GAME_ENEMY_MASK;
    g->defeated[byte]=(g->defeated[byte]&~(GAME_ENEMY_MASK<<shift))|(mask<<shift);
    if(shift>8-GAME_ENEMIES)g->defeated[byte+1]=(g->defeated[byte+1]&~(GAME_ENEMY_MASK>>(8-shift)))|(mask>>(8-shift));
}
enum { START_CONTINUE=1,START_NEW=2,START_NETWORK=4,START_TITLE=8 };
void game_title(Game *g,uint8_t has_save);
enum { NET_HIT=1,NET_PICKUP,NET_SHOT };
uint8_t game_net_event(Game *g,uint8_t type,uint8_t slot,uint8_t direction);
void game_damage_enemy(Game *g,uint8_t slot,uint8_t direction);
void game_fly_init(Game *g,uint8_t slot);
void game_enemy_start(Game *g,uint8_t slot);
int8_t game_wave(uint8_t phase);
uint8_t game_collect(Game *g,uint8_t slot);
void game_award(Game *g,uint8_t loot);
uint8_t game_loot(uint8_t kind,uint8_t random);
/* These two read-only providers are implemented by the asset layer. */
uint8_t game_solid(uint8_t room,int16_t tx,int16_t ty);
uint8_t game_water_site(uint8_t room,uint8_t cell);
uint8_t game_jump_site(uint8_t room,uint8_t cell);
uint8_t game_burn_count(uint8_t room);
uint8_t game_statue(uint8_t room,uint8_t slot,Enemy *origin);
uint8_t game_burn_slot(uint8_t room,int16_t x,int16_t y);
uint8_t game_shot_solid(uint8_t room,int16_t x,int16_t y);
uint8_t game_enemy_solid(uint8_t room,int16_t tx,int16_t ty);
uint8_t game_neighbor(uint8_t room,uint8_t direction);
void game_spawn(uint8_t room,uint8_t slot,Enemy *enemy);
void game_reset(Game *g);
void game_retry(Game *g);
void game_checkpoint(Game *g);
void game_update(Game *g,uint8_t buttons);
#endif
