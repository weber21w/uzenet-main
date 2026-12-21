#include "coop.h"
#include <string.h>
#ifdef GAW_DUNGEON_COMBAT
#include "dungeon_combat.h"
#endif
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif
/* Kind and HP share one byte. Stun (0..20) and direction share another.
 * Movement, freeze/loot, phase and incarnation retain all eight bits. */
#ifdef GAW_DUNGEON_COMBAT
static const uint8_t wire_kinds[] PROGMEM={0,67,71,95};
#else
static const uint8_t wire_kinds[] PROGMEM={0,32,33,36,38,39,41,42,43,46,51,58,35,44};
#endif
static uint8_t kind_code(uint8_t kind){
    for(uint8_t i=0;i<sizeof wire_kinds;i++)if(pgm_read_byte(wire_kinds+i)==kind)return i;
#ifdef GAW_DUNGEON_COMBAT
    return 255;
#else
    return 15;
#endif
}
static uint8_t expand_enemy(const uint8_t *p,uint8_t v[10]){
    uint8_t kind=p[2]&15;
    if(kind>=sizeof wire_kinds||(p[3]&128)||(p[3]&31)>20)return 0;
    v[0]=p[0];v[1]=p[1];v[2]=pgm_read_byte(wire_kinds+kind);v[3]=p[2]>>4;
    v[4]=(p[3]>>5)&3;v[5]=p[3]&31;
    memcpy(v+6,p+4,4);return 1;
}
Coop coop;
static uint16_t word(const uint8_t *p){return p[0]|(uint16_t)p[1]<<8;}
static void put(uint8_t *p,uint16_t v){p[0]=v;p[1]=v>>8;}
static uint8_t newer(uint16_t a,uint16_t b){return (int16_t)(a-b)>0;}
static uint8_t valid_phase(const uint8_t *v){
    uint8_t kind=v[2],state=v[8],phase=state&7;
#ifdef GAW_DUNGEON_COMBAT
    if(kind==67){
        if(v[3]>6)return 0;
        if(!v[3])return state==ENEMY_CHOOSE||(state==ENEMY_DYING&&!v[5]&&v[6]&&v[6]<=GAME_DEATH_FRAMES);
        if(state==ENEMY_APPEAR)return !v[5]&&v[6]&&v[6]<=30;
        return (state>>4)<4&&(state&15)<=ENEMY_RECOVER&&v[6]<=32;
    }
    if(kind==71){
        if(v[3]>2)return 0;
        if(!v[3])return state==ENEMY_CHOOSE||(state==ENEMY_DYING&&!v[5]&&v[6]&&v[6]<=GAME_DEATH_FRAMES);
        if(state==ENEMY_APPEAR)return !v[5]&&v[6]&&v[6]<=30;
        uint8_t mode=state&15,limit=mode==ENEMY_WINDUP?96:mode==ENEMY_RECOVER?64:160;
        return (state>>4)<8&&mode<=ENEMY_RECOVER&&v[6]<=limit;
    }
    if(kind==95){
        if(v[3]>6)return 0;
        if(!v[3])return state==ENEMY_CHOOSE||(state==ENEMY_DYING&&!v[5]&&v[6]&&v[6]<=GAME_DEATH_FRAMES);
        if(state==ENEMY_APPEAR)return !v[5]&&v[6]&&v[6]<=30;
        uint8_t mode=state&15,subpixel=state>>4;
        return mode==ENEMY_WALK?(subpixel==0||subpixel==2)&&v[6]<=16:!subpixel&&(mode==ENEMY_RECOVER?v[6]<=32:(mode==ENEMY_CHOOSE||mode==ENEMY_WINDUP)&&!v[6]);
    }
#endif
    if(state==ENEMY_LEAF_START)return kind==58&&v[3]&&!v[5]&&v[6]&&v[6]<=GAME_LEAF_START_FRAMES;
    if(state==ENEMY_APPEAR)return kind&&kind!=46&&kind!=51&&kind!=58&&v[3]&&!v[5]&&v[6]&&v[6]<=GAME_APPEAR_FRAMES;
    if(!v[3]&&state==ENEMY_DYING)return kind&&!v[5]&&v[6]&&v[6]<=GAME_DEATH_FRAMES;
    if(GAME_FLY(kind))return state<10&&(!v[3]||v[6]<=128);
    if(kind==51){
        if((state>>3)>=(phase==ENEMY_CHARGE?24:13))return 0;
        uint8_t limit=phase==ENEMY_CHARGE?32:phase==ENEMY_HIDDEN?127:phase==ENEMY_RISE?27:phase==ENEMY_SINK?40:0;
        /* Dead actors reuse their timer for pickup expiry. */
        return limit&&(!v[3]||v[6]<=limit);
    }
    return state<=ENEMY_RECOVER||phase==ENEMY_CHARGE||
        (kind==46&&state>=ENEMY_HIDDEN&&state<=ENEMY_SINK);
}
static void own(Coop *c,Game *g){
    if(!c->have_state){
        g->can_split=0;memset(g->burned,0,sizeof g->burned);memset(&g->fly,0,sizeof g->fly);memset(g->statues,GAME_STATUES(g->room)?64:0,sizeof g->statues);g->statue_freeze=0;g->room_changed=1;
        for(uint8_t i=0;i<GAME_ENEMIES;i++){
            memset(g->enemies+i,0,sizeof(Enemy));g->enemy_state[i]=ENEMY_CHOOSE;g->generation[i]=1;
            if(!(game_defeated(g,g->room)&(1<<i)))game_spawn(g->room,i,g->enemies+i);
            game_enemy_start(g,i);
        }
        memset(g->projectiles,0,sizeof g->projectiles);
    }
    c->owner=c->seat;c->epoch+=2;if(!c->epoch)c->epoch=2+c->seat;
    c->received=c->accepted=c->request=c->count=c->head=c->ack_pending=0;c->have_state=1;
    g->net_mode=1;
}
void coop_reset(Coop *c,Game *g,uint8_t seat){
    memset(c,0,sizeof(*c));c->seat=seat;c->owner=seat;c->room=g->room;
    c->peer_room=255;c->peer_age=255;c->epoch=2+seat;c->ready=1;c->have_state=1;
    g->net_mode=1;g->peer_room=255;
}
void coop_tick(Coop *c,Game *g){
    if(!c->ready)return;
    if(c->age<65535)++c->age;
    if(c->peer_age<255)++c->peer_age;
    if(!g->net_mode){c->room=255;}
    if(c->room!=g->room){
        c->room=g->room;c->age=0;own(c,g);
        if(c->peer_age<180 && c->peer_room==g->room){
            c->owner=c->seat^1;c->epoch=c->peer_epoch;c->have_state=0;g->net_mode=2;
        }
    }
    if(c->peer_age>=180 || c->peer_room!=g->room){
        g->peer_room=255;
        if(c->owner!=c->seat)own(c,g);
    }
    g->net_mode=c->owner==c->seat?1:2;
    if(!c->have_state){memset(g->enemies,0,sizeof g->enemies);memset(g->projectiles,0,sizeof g->projectiles);}
}
void coop_announce(const Coop *c,const Game *g,uint8_t p[4]){
    p[0]=g->room;p[1]=(c->age>127?127:c->age)|(c->owner<<7);put(p+2,c->epoch);
}
void coop_presence(Coop *c,Game *g,const uint8_t p[4]){
    uint16_t epoch=word(p+2);uint8_t peer=c->seat^1,room=p[0],owner=p[1]>>7,peer_age=p[1]&127;
    uint16_t age=c->age>127?127:c->age;
    uint8_t peer_wins=peer_age>age+16?1:age>(uint16_t)peer_age+16?0:peer<c->seat;
    if(room>=GAME_ROOM_COUNT||!epoch)return;
    c->peer_room=room;c->peer_owner=owner;c->peer_epoch=epoch;c->peer_age=0;
    if(room!=g->room)return;
    if(c->owner==peer){
        if(owner==peer){
            if(c->epoch!=epoch){c->epoch=epoch;c->received=c->request=c->count=c->head=0;c->have_state=0;}
        }else if(!peer_wins)own(c,g);
    }else if(owner==peer && peer_wins){
        /* A resident wins over a newcomer, regardless of seat number.
         * Near-simultaneous entries use a stable seat tie-break. */
        c->owner=peer;c->epoch=epoch;c->received=c->request=c->count=c->head=0;c->have_state=0;
    }
    g->net_mode=c->owner==c->seat?1:2;
    if(!c->have_state){memset(g->enemies,0,sizeof g->enemies);memset(g->projectiles,0,sizeof g->projectiles);}
}

void coop_pose(Coop *c,Game *g,const uint8_t p[4]){
    if(c->peer_age>=180 || c->peer_room!=g->room || p[3]>24)return;
    g->peer_room=c->peer_room;g->peer_x=p[0];g->peer_y=p[1];g->peer_pose=p[2];g->peer_attack=p[3];
}
uint8_t coop_enqueue(Coop *c,Game *g,uint8_t type,uint8_t slot,uint8_t direction){
    uint8_t i,gen;
    if(!c->ready || c->owner==c->seat || !c->have_state || c->count==8)return 0;
    if(type==NET_SHOT){if(slot>=4)return 0;gen=g->shot_generation[slot];}
    else {if(slot>=GAME_ENEMIES)return 0;gen=g->generation[slot];}
    for(i=0;i<c->count;i++){
        const uint8_t *q=c->pending[(c->head+i)&7];
        if(q[0]==type && q[1]==slot && q[2]==gen && (type!=NET_HIT||q[3]==direction))return 0;
    }
    uint8_t *q=c->pending[(c->head+c->count)&7];
    q[0]=type;q[1]=slot;q[2]=gen;q[3]=direction;
    if(!c->count)++c->request;
    ++c->count;return 1;
}
uint8_t game_net_event(Game *g,uint8_t type,uint8_t slot,uint8_t direction){
    return coop_enqueue(&coop,g,type,slot,direction);
}
uint8_t coop_packet(Coop *c,const Game *g,uint8_t *p){
    uint8_t i,at=10;
    if(!c->ready)return 0;
    p[0]='G';p[1]=COOP_VERSION;p[3]=g->room;put(p+4,c->epoch);put(p+8,c->session);
    if(c->owner!=c->seat){
        if(!c->count || !c->have_state)return 0;
        p[2]=COOP_REQUEST;put(p+6,c->request);memcpy(p+10,c->pending[c->head],4);return 14;
    }
    if(c->peer_age>=180 || c->peer_room!=g->room)return 0;
    p[2]=COOP_STATE;put(p+6,++c->serial);
    p[at++]=g->tick;p[at++]=g->random;p[at++]=g->can_split;p[at++]=game_defeated(g,g->room);
    for(i=0;i<GAME_ENEMIES;i++){
        const Enemy *e=g->enemies+i;
        p[at++]=e->x;p[at++]=e->y;p[at++]=kind_code(e->kind)|(e->hp<<4);
        p[at++]=e->stun|(e->direction<<5);p[at++]=e->decision;p[at++]=e->drop;
        p[at++]=g->enemy_state[i];p[at++]=g->generation[i];
    }
    for(i=0;i<4;i++){
        const Projectile *s=g->projectiles+i;
        p[at++]=s->x;p[at++]=s->y;p[at++]=s->direction;p[at++]=s->life;
        p[at++]=s->kind;p[at++]=s->reflected;p[at++]=g->shot_generation[i];
    }
#ifdef GAW_DUNGEON_COMBAT
    /* No outdoor terrain marks in this bank. Keep complete monotonic quest
     * facts in that existing payload area, atomically with the battle. */
    put(p+at,g->quests);memset(p+at+2,0,GAME_BURN_BYTES-2);at+=GAME_BURN_BYTES;
#else
    memcpy(p+at,g->burned,GAME_BURN_BYTES);at+=GAME_BURN_BYTES;
#endif
    put(p+at,g->fly.x);put(p+at+2,g->fly.y);put(p+at+4,g->fly.vx);put(p+at+6,g->fly.vy);
    p[at+8]=g->fly.phase;p[at+9]=g->fly.radius;at+=GAME_FLY_BYTES;
    memcpy(p+at,g->statues,2);p[at+2]=g->statue_freeze;at+=GAME_STATUE_BYTES;
    if(c->ack_pending){p[2]=COOP_ACK;put(p+at,c->accepted);p[at+2]=c->ack_reward;at+=3;}
    return at; /* Complete, atomically applied battle snapshot and result. */
}
uint8_t coop_receive(Coop *c,Game *g,const uint8_t *p,uint8_t n){
    uint8_t i,at=14;uint16_t seq;
    if(!c->ready || n<10 || p[0]!='G' || p[1]!=COOP_VERSION || p[3]!=g->room || word(p+4)!=c->epoch || word(p+8)!=c->session)return 0;
    seq=word(p+6);
    if(p[2]==COOP_STATE||p[2]==COOP_ACK){
        if(c->owner==c->seat || (n!=(p[2]==COOP_ACK?COOP_PACKET:COOP_SNAPSHOT)) || (c->have_state&&!newer(seq,c->received)))return 0;
#ifdef GAW_DUNGEON_COMBAT
        if(p[12])return 0;
#else
        if(p[12]&~GAME_ENEMY_MASK)return 0;
#endif
        if(p[13]&~GAME_ENEMY_MASK)return 0;
        /* Validate the entire message before changing visible state. */
        uint8_t flyers=0;
        for(i=0;i<GAME_ENEMIES;i++,at+=8){
            uint8_t v[10];if(!expand_enemy(p+at,v))return 0; /* Wire table is the kind whitelist. */
            if(v[3]>14||v[4]>3||(!v[3]&&v[7]&&(v[7]<LOOT_HORN||v[7]>LOOT_KEY))||!valid_phase(v))return 0;
            if(GAME_FLY(v[2])&&++flyers>1)return 0;
        }
        for(i=0;i<4;i++,at+=7)if(p[at+2]>(p[at+4]>=3?7:3)||p[at+3]>(p[at+4]>=3?96:128)||p[at+4]>4||p[at+5]>1)return 0;
#ifdef GAW_DUNGEON_COMBAT
        if(word(p+at)&~DUNGEON_QUEST_MASK)return 0;
        for(i=2;i<GAME_BURN_BYTES;i++)if(p[at+i])return 0;
#else
        for(i=0;i<GAME_BURN_BYTES*8;i++)if(i>=game_burn_count(g->room)&&(p[at+(i>>3)]&(1<<(i&7))))return 0;
#endif
        at+=GAME_BURN_BYTES;
        if(p[at+9]>16||(int16_t)word(p+at+4)<-258||(int16_t)word(p+at+4)>516||
           (int16_t)word(p+at+6)<-258||(int16_t)word(p+at+6)>516)return 0;
        if(!flyers)for(i=0;i<GAME_FLY_BYTES;i++)if(p[at+i])return 0;
        for(i=0;i<2;i++)if(GAME_STATUES(g->room)?p[at+GAME_FLY_BYTES+i]>128:p[at+GAME_FLY_BYTES+i]!=0)return 0;
        if(!GAME_STATUES(g->room)&&p[at+GAME_FLY_BYTES+2])return 0;
        if(p[2]==COOP_ACK && p[COOP_SNAPSHOT+2] && (p[COOP_SNAPSHOT+2]<LOOT_HORN||p[COOP_SNAPSHOT+2]>LOOT_KEY))return 0;
        at=10;g->tick=p[at++];g->random=p[at++];g->can_split=p[at++]&GAME_ENEMY_MASK;game_set_defeated(g,g->room,p[at++]);
        for(i=0;i<GAME_ENEMIES;i++){
            Enemy *e=g->enemies+i;
            uint8_t v[10];expand_enemy(p+at,v);at+=8;
            if(e->hp&&!v[3])g->sounds|=SFX_KILL;
            e->x=v[0];e->y=v[1];e->kind=v[2];e->hp=v[3];
            if(e->kind==51&&e->y>=224)e->y-=256;
            e->direction=v[4];e->stun=v[5];e->decision=v[6];e->drop=v[7];
            g->enemy_state[i]=v[8];g->generation[i]=v[9];
        }
        for(i=0;i<4;i++){
            Projectile *s=g->projectiles+i;
            s->x=p[at++];s->y=p[at++];s->direction=p[at++];s->life=p[at++];
            s->kind=p[at++];s->reflected=p[at++];g->shot_generation[i]=p[at++];
        }
#ifdef GAW_DUNGEON_COMBAT
        dungeon_merge_quests(g,word(p+at));
#else
        if(memcmp(g->burned,p+at,GAME_BURN_BYTES))g->room_changed=1;
        memcpy(g->burned,p+at,GAME_BURN_BYTES);
#endif
        at+=GAME_BURN_BYTES;
        g->fly=(Fly){word(p+at),word(p+at+2),(int16_t)word(p+at+4),(int16_t)word(p+at+6),p[at+8],p[at+9]};
        memcpy(g->statues,p+at+GAME_FLY_BYTES,2);g->statue_freeze=p[at+GAME_FLY_BYTES+2];
        c->received=seq;c->have_state=1;
        if(p[2]==COOP_ACK && c->count && word(p+COOP_SNAPSHOT)==c->request){
            uint8_t reward=p[COOP_SNAPSHOT+2];
            if(reward){
                game_award(g,reward);
            }
            c->head=(c->head+1)&7;--c->count;++c->request;
        }
        return 1;
    }
    if(p[2]==COOP_REQUEST){
        if(c->owner!=c->seat || n!=14 || p[10]<NET_HIT||p[10]>NET_SHOT || (p[10]!=NET_HIT&&p[13]>3))return 0;
        if(seq==c->accepted){c->ack_pending=1;return 1;}
        if(!newer(seq,c->accepted))return 0;
        uint8_t slot=p[11],reward=0;
        if(p[10]==NET_SHOT){
            if(slot>=4)return 0;
            Projectile *s=g->projectiles+slot;
            if(g->shot_generation[slot]==p[12] && s->life){
                if(p[13]<2){s->life=0;}else {s->direction^=s->kind==4?6:1;s->reflected=1;s->life=10;}
            }
        }else{
            if(slot>=GAME_ENEMIES)return 0;
            if(g->generation[slot]==p[12]){
                if(p[10]==NET_HIT)game_damage_enemy(g,slot,p[13]&3);
                else if(!g->enemies[slot].hp&&g->enemies[slot].drop&&g->enemy_state[slot]!=ENEMY_DYING){
                    reward=g->enemies[slot].drop;g->enemies[slot].drop=0;
#ifdef GAW_DUNGEON_COMBAT
                    if(slot==6&&reward==LOOT_KEY&&!g->enemies[slot].kind&&dungeon_key_receipt(g->room)){dungeon_merge_quests(g,dungeon_key_receipt(g->room));reward=0;}
#endif
                    if(reward==LOOT_FREEZE)game_award(g,reward);
                }
            }
        }
        c->accepted=seq;c->ack_reward=reward;c->ack_pending=1;return 1;
    }

    return 0;
}
