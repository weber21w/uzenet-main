#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "game/coop.h"
#include "game/dungeon_combat.h"
int main(void){
    Game a,b;Coop ca,cb;uint8_t p[COOP_PACKET],presence[4];
    memset(&a,0,sizeof a);memset(&b,0,sizeof b);a.room=b.room=13;a.health=b.health=24;
    coop_reset(&ca,&a,0);coop_reset(&cb,&b,1);
    coop_announce(&ca,&a,presence);coop_presence(&cb,&b,presence);
    coop_announce(&cb,&b,presence);coop_presence(&ca,&a,presence);
    assert(ca.owner==0&&cb.owner==0&&b.net_mode==2);
    a.enemies[0]=(Enemy){.kind=67,.hp=6,.x=80,.y=80};a.generation[0]=3;
    for(unsigned phase=0;phase<4;phase++)for(unsigned mode=0;mode<=ENEMY_RECOVER;mode++)for(unsigned timer=0;timer<=32;timer++){
        a.enemy_state[0]=mode|(phase<<4);a.enemies[0].decision=timer;
        unsigned n=coop_packet(&ca,&a,p);assert(n==COOP_SNAPSHOT&&n<=128);
        assert(coop_receive(&cb,&b,p,n));assert(!memcmp(a.enemies,b.enemies,sizeof a.enemies));assert(a.enemy_state[0]==b.enemy_state[0]);
    }
    a.enemy_state[0]=ENEMY_WALK;a.enemies[0].decision=20;
    unsigned n=coop_packet(&ca,&a,p);p[20]=0x40;Game before=b;Coop cb_before=cb;
    assert(!coop_receive(&cb,&b,p,n));assert(!memcmp(&b,&before,sizeof b)&&!memcmp(&cb,&cb_before,sizeof cb));
    n=coop_packet(&ca,&a,p);assert(coop_receive(&cb,&b,p,n));
    assert(coop_enqueue(&cb,&b,NET_HIT,0,4));n=coop_packet(&cb,&b,p);
    a.enemies[0].x=220;a.enemies[0].y=144;a.enemy_state[0]=ENEMY_APPEAR;a.enemies[0].decision=30;
    assert(coop_receive(&ca,&a,p,n));assert(a.enemies[0].hp==4&&a.enemy_state[0]==ENEMY_CHOOSE);
    assert(coop_receive(&ca,&a,p,n));assert(a.enemies[0].hp==4);
    n=coop_packet(&ca,&a,p);assert(coop_receive(&cb,&b,p,n));assert(!cb.count&&b.enemies[0].hp==4);
    a.enemies[0].kind=71;a.enemies[0].hp=2;a.enemies[0].stun=0;
    for(unsigned heading=0;heading<8;heading++)for(unsigned mode=0;mode<=ENEMY_RECOVER;mode++){
        a.enemy_state[0]=mode|(heading<<4);a.enemies[0].decision=mode==ENEMY_WINDUP?96:mode==ENEMY_RECOVER?64:160;
        n=coop_packet(&ca,&a,p);assert(coop_receive(&cb,&b,p,n));assert(b.enemies[0].kind==71&&b.enemy_state[0]==a.enemy_state[0]);
    }
    a.enemies[0].kind=95;a.enemies[0].hp=6;a.enemies[0].decision=0;
    for(unsigned phase=0;phase<=2;phase+=2)for(unsigned timer=0;timer<=16;timer++){
        a.enemy_state[0]=ENEMY_WALK|(phase<<4);a.enemies[0].decision=timer;
        n=coop_packet(&ca,&a,p);assert(coop_receive(&cb,&b,p,n));assert(b.enemies[0].kind==95&&b.enemy_state[0]==a.enemy_state[0]);
    }
    for(unsigned timer=0;timer<=32;timer++){
        a.enemy_state[0]=ENEMY_RECOVER;a.enemies[0].decision=timer;
        n=coop_packet(&ca,&a,p);assert(coop_receive(&cb,&b,p,n));
    }
    a.enemy_state[0]=ENEMY_WALK;a.enemies[0].decision=16;n=coop_packet(&ca,&a,p);p[20]=0x11;before=b;cb_before=cb;
    assert(!coop_receive(&cb,&b,p,n));assert(!memcmp(&b,&before,sizeof b)&&!memcmp(&cb,&cb_before,sizeof cb));
    a.room=b.room=ca.room=cb.room=ca.peer_room=cb.peer_room=15;
    game_set_defeated(&a,15,31);a.enemies[6]=(Enemy){.x=128,.y=96,.drop=LOOT_KEY};a.generation[6]=1;
    n=coop_packet(&ca,&a,p);assert(coop_receive(&cb,&b,p,n));
    assert(coop_enqueue(&cb,&b,NET_PICKUP,6,0));n=coop_packet(&cb,&b,p);
    assert(coop_receive(&ca,&a,p,n));assert(a.quests&1);assert(!a.enemies[6].drop);
    assert(coop_receive(&ca,&a,p,n));
    n=coop_packet(&ca,&a,p);assert(coop_receive(&cb,&b,p,n));assert(b.keys==1&&(b.quests&1));
    assert(!coop_receive(&cb,&b,p,n));assert(a.keys==1&&b.keys==1);dungeon_room_update(&b);assert(!b.enemies[6].drop);
    dungeon_merge_quests(&b,1);assert(b.keys==1);
    for(unsigned i=0;i<2;i++){
        uint8_t room=i?3:12;
        a.room=b.room=ca.room=cb.room=ca.peer_room=cb.peer_room=room;
        memset(a.enemies,0,sizeof a.enemies);memset(a.enemy_state,0,sizeof a.enemy_state);game_set_defeated(&a,room,i?7:31);dungeon_room_update(&a);
        assert(a.enemies[6].drop==LOOT_KEY);n=coop_packet(&ca,&a,p);assert(coop_receive(&cb,&b,p,n));
        assert(coop_enqueue(&cb,&b,NET_PICKUP,6,0));n=coop_packet(&cb,&b,p);assert(coop_receive(&ca,&a,p,n));
        n=coop_packet(&ca,&a,p);assert(coop_receive(&cb,&b,p,n));assert(a.keys==i+2&&b.keys==i+2);
        assert(!coop_receive(&cb,&b,p,n));dungeon_room_update(&b);assert(!b.enemies[6].drop);
    }
    a.room=b.room=ca.room=cb.room=ca.peer_room=cb.peer_room=5;
    memset(a.enemies,0,sizeof a.enemies);memset(a.enemy_state,0,sizeof a.enemy_state);game_set_defeated(&a,5,7);dungeon_room_update(&a);
    assert((a.quests&DUNGEON_GATE_164)&&!(b.quests&DUNGEON_GATE_164));dungeon_geometry_sync(&b);assert(dungeon_collision(5,14,2)==-1);
    n=coop_packet(&ca,&a,p);p[99]|=128;before=b;cb_before=cb;
    assert(!coop_receive(&cb,&b,p,n));assert(!memcmp(&b,&before,sizeof b)&&!memcmp(&cb,&cb_before,sizeof cb));assert(dungeon_collision(5,14,2)==-1);
    p[99]&=127;assert(coop_receive(&cb,&b,p,n));assert(b.quests&DUNGEON_GATE_164);assert(dungeon_collision(5,14,2)==0);assert(a.keys==3&&b.keys==3);
    a.room=b.room=ca.room=cb.room=ca.peer_room=cb.peer_room=9;game_set_defeated(&a,9,31);dungeon_room_update(&a);
    n=coop_packet(&ca,&a,p);assert(coop_receive(&cb,&b,p,n));assert(b.quests&DUNGEON_BRIDGE_181);assert(dungeon_collision(9,14,12)==0);assert(a.keys==3&&b.keys==3);
    puts("PASS dungeon actor phases, atomic malformed state/fact rejection, trusted hits, three shared keys, duplicates and geometry takeover state");return 0;
}
