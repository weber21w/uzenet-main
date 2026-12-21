#ifndef GAW_COOP_H
#define GAW_COOP_H
#include "core.h"
#ifdef GAW_DUNGEON_COMBAT
#define COOP_VERSION 9
#else
#define COOP_VERSION 8
#endif
#define COOP_PACKET (45+8*GAME_ENEMIES+GAME_BURN_BYTES+GAME_FLY_BYTES+GAME_STATUE_BYTES)
#define COOP_SNAPSHOT (42+8*GAME_ENEMIES+GAME_BURN_BYTES+GAME_FLY_BYTES+GAME_STATUE_BYTES)
enum { COOP_STATE=1,COOP_REQUEST,COOP_ACK };
typedef struct {
    uint16_t epoch,serial,received,request,accepted,age,session;
    uint8_t seat,owner,room,peer_room,peer_owner,peer_age,ready,have_state;
    uint16_t peer_epoch;
    uint8_t pending[8][4],head,count,ack_reward,ack_pending;
} Coop;
extern Coop coop;
void coop_reset(Coop *c,Game *g,uint8_t seat);
void coop_tick(Coop *c,Game *g);
void coop_presence(Coop *c,Game *g,const uint8_t p[4]);
void coop_pose(Coop *c,Game *g,const uint8_t p[4]);
void coop_announce(const Coop *c,const Game *g,uint8_t p[4]);
uint8_t coop_packet(Coop *c,const Game *g,uint8_t *p);
uint8_t coop_receive(Coop *c,Game *g,const uint8_t *p,uint8_t n);
uint8_t coop_enqueue(Coop *c,Game *g,uint8_t type,uint8_t slot,uint8_t direction);
#endif
