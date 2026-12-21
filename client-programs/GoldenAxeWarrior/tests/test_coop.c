#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "game/coop.h"
#include "game/save.h"
static uint8_t packet[COOP_PACKET];
static void presence(Coop *a,Game *ga,Coop *b,Game *gb){
    uint8_t p[4];coop_announce(a,ga,p);coop_presence(b,gb,p);
}
static void sync_state(Coop *a,Game *ga,Coop *b,Game *gb){
    uint8_t n=coop_packet(a,ga,packet);assert(n==COOP_SNAPSHOT);
    assert(coop_receive(b,gb,packet,n));
    assert(!memcmp(ga->enemies,gb->enemies,sizeof ga->enemies));
    assert(!memcmp(ga->projectiles,gb->projectiles,sizeof ga->projectiles));
    assert(!memcmp(ga->generation,gb->generation,sizeof ga->generation));
    assert(!memcmp(ga->burned,gb->burned,sizeof ga->burned));
    assert(!memcmp(&ga->fly,&gb->fly,sizeof ga->fly));
    assert(!memcmp(ga->statues,gb->statues,sizeof ga->statues));
    assert(ga->statue_freeze==gb->statue_freeze);
    assert(game_defeated(ga,ga->room)==game_defeated(gb,gb->room));
}
int main(void){
    Game master,guest;Coop host,client;uint8_t n,old[COOP_PACKET],save[GAME_SAVE_BYTES];
    game_reset(&master);game_reset(&guest);coop_reset(&host,&master,0);coop_reset(&client,&guest,1);
    presence(&host,&master,&client,&guest);presence(&client,&guest,&host,&master);
    assert(host.owner==0&&client.owner==0&&guest.net_mode==2);
    memset(master.enemies,0,sizeof master.enemies);memset(master.projectiles,0,sizeof master.projectiles);
    master.enemies[0]=(Enemy){80,80,32,6,0,0,0,0};master.generation[0]=1;
    master.enemies[1]=(Enemy){96,80,39,6,1,0,0,0};master.can_split=2;
    master.projectiles[0]=(Projectile){120,40,1,100,0,0};master.shot_generation[0]=3;
    sync_state(&host,&master,&client,&guest);
    /* Client saw a hit; authority has since moved the target far away. */
    assert(coop_enqueue(&client,&guest,NET_HIT,0,3));
    n=coop_packet(&client,&guest,packet);memcpy(old,packet,n);
    master.enemies[0].x=220;master.enemies[0].y=144;
    assert(coop_receive(&host,&master,packet,n));assert(master.enemies[0].hp==4);
    assert(coop_receive(&host,&master,packet,n));assert(master.enemies[0].hp==4);
    n=coop_packet(&host,&master,packet);host.ack_pending=0;
    assert(coop_receive(&client,&guest,packet,n));assert(!client.count);
    assert(!coop_receive(&client,&guest,packet,n));
    sync_state(&host,&master,&client,&guest);
    /* Multiple enemies per swing are separate requests, queued in order. */
    assert(coop_enqueue(&client,&guest,NET_HIT,0,3));
    assert(coop_enqueue(&client,&guest,NET_HIT,1,3));
    for(unsigned i=0;i<2;i++){
        n=coop_packet(&client,&guest,packet);assert(coop_receive(&host,&master,packet,n));
        n=coop_packet(&host,&master,packet);host.ack_pending=0;assert(coop_receive(&client,&guest,packet,n));
    }
    assert(master.enemies[0].hp==2&&master.enemies[1].hp==4&&master.enemies[2].hp==6);
    assert(master.generation[2]==2);sync_state(&host,&master,&client,&guest);
    /* A weak projectile can be reflected using the client's observation,
     * even when the authoritative projectile has already moved away. */
    assert(coop_enqueue(&client,&guest,NET_SHOT,0,2));
    n=coop_packet(&client,&guest,packet);master.projectiles[0].x=240;
    assert(coop_receive(&host,&master,packet,n));
    assert(master.projectiles[0].reflected&&master.projectiles[0].life==10);
    n=coop_packet(&host,&master,packet);host.ack_pending=0;assert(coop_receive(&client,&guest,packet,n));
    assert(!memcmp(master.projectiles,guest.projectiles,sizeof master.projectiles));
    master.random=195; /* Source table bucket guarantees a five-horn drop. */
    assert(coop_enqueue(&client,&guest,NET_HIT,0,3));
    n=coop_packet(&client,&guest,packet);assert(coop_receive(&host,&master,packet,n));
    n=coop_packet(&host,&master,packet);host.ack_pending=0;assert(coop_receive(&client,&guest,packet,n));
    assert(!master.enemies[0].hp&&master.enemies[0].drop);
    sync_state(&host,&master,&client,&guest);
    for(unsigned frame=0;frame<GAME_DEATH_FRAMES;frame++)game_update(&master,0);
    sync_state(&host,&master,&client,&guest);
    guest.coins=0;guest.health=10;
    assert(coop_enqueue(&client,&guest,NET_PICKUP,0,0));n=coop_packet(&client,&guest,packet);memcpy(old,packet,n);
    assert(coop_receive(&host,&master,packet,n));assert(!master.enemies[0].drop);
    assert(coop_receive(&host,&master,packet,n));
    n=coop_packet(&host,&master,packet);host.ack_pending=0;
    assert(coop_receive(&client,&guest,packet,n));assert(guest.coins==5&&guest.health==10);
    assert(!coop_receive(&client,&guest,packet,n));assert(guest.coins==5);
    /* Health and magic use typed receipts; a duplicate cannot grant twice. */
    guest.health=guest.mana=5;
    for(unsigned t=0;t<2;t++){
        master.enemies[3]=(Enemy){120,80,32,0,0,0,0,t?LOOT_MAGIC:LOOT_HEALTH};++master.generation[3];
        sync_state(&host,&master,&client,&guest);
        assert(coop_enqueue(&client,&guest,NET_PICKUP,3,0));n=coop_packet(&client,&guest,packet);
        uint8_t owner_health=master.health,owner_mana=master.mana;
        assert(coop_receive(&host,&master,packet,n));n=coop_packet(&host,&master,packet);host.ack_pending=0;
        assert(coop_receive(&client,&guest,packet,n));assert(!coop_receive(&client,&guest,packet,n));
        assert(guest.health==13&&guest.mana==(t?13:5)&&guest.coins==5);
        assert(master.health==owner_health&&master.mana==owner_mana);
    }
    /* A delayed hit cannot hit a split child reusing an old enemy slot. */
    sync_state(&host,&master,&client,&guest);
    assert(coop_enqueue(&client,&guest,NET_HIT,2,1));n=coop_packet(&client,&guest,packet);
    ++master.generation[2];assert(coop_receive(&host,&master,packet,n));assert(master.enemies[2].hp==6);
    n=coop_packet(&host,&master,packet);host.ack_pending=0;assert(coop_receive(&client,&guest,packet,n));
    /* Snapshot validation is atomic, and old snapshots cannot undo a kill. */
    n=coop_packet(&host,&master,packet);memcpy(old,packet,n);packet[17]=255;
    Game before=guest;assert(!coop_receive(&client,&guest,packet,n));assert(!memcmp(&before,&guest,sizeof guest));
    assert(coop_receive(&client,&guest,old,n));assert(!coop_receive(&client,&guest,old,n));
    /* Departure hands the latest complete battle to the remaining player. */
    master.room=2;coop_tick(&host,&master);presence(&host,&master,&client,&guest);coop_tick(&client,&guest);
    assert(client.owner==1&&guest.net_mode==1&&guest.enemies[1].hp==4);
    assert(!coop_receive(&client,&guest,old,n));
    /* Joining an occupied room follows its resident, including seat 1. */
    master.room=guest.room;coop_tick(&host,&master);presence(&client,&guest,&host,&master);
    assert(host.owner==1&&master.net_mode==2);
    presence(&host,&master,&client,&guest);
    sync_state(&client,&guest,&host,&master);
    /* Losing presence resumes locally from the accepted state. */
    for(unsigned i=0;i<181;i++)coop_tick(&host,&master);
    assert(host.owner==0&&master.net_mode==1);
    master.quests=0x1234;game_save_pack(&master,save);assert(save[0]==GAME_SAVE_VERSION);
    assert(game_save_unpack(&guest,save)&&guest.quests==0x1234&&guest.net_mode==0);
    /* Current format only: every current room fits; stale formats are rejected. */
    guest.visited=GAME_VISITED_MASK;game_set_defeated(&guest,36,3);
    game_save_pack(&guest,save);
    assert(game_save_unpack(&master,save)&&master.visited==GAME_VISITED_MASK&&game_defeated(&master,36)==3);
    save[0]=10;assert(!game_save_valid(save));
#if GAME_ROOM_COUNT < 32
    master.visited|=1UL<<GAME_ROOM_COUNT;game_save_pack(&master,save);assert(!game_save_valid(save));
#endif
    /* Presence and snapshots support the appended outdoor room IDs. */
    game_reset(&master);game_reset(&guest);master.room=guest.room=16;
    coop_reset(&host,&master,0);coop_reset(&client,&guest,1);
    presence(&host,&master,&client,&guest);presence(&client,&guest,&host,&master);
    assert(host.peer_room==16&&client.owner==0);
    master.burned[0]=1;master.burned[8]=8;
    master.enemies[2]=(Enemy){152,128,43,14,1,0,32,0};master.enemy_state[2]=ENEMY_WINDUP;
    master.enemies[0]=(Enemy){80,80,42,12,0,0,16,0};master.projectiles[0]=(Projectile){120,40,1,100,2,0};
    master.enemies[1]=(Enemy){120,80,58,2,3,0,8,0};master.enemy_state[1]=ENEMY_CHARGE|(31<<3);
    sync_state(&host,&master,&client,&guest);
    master.enemies[3]=(Enemy){120,80,32,0,0,0,0,LOOT_FREEZE};
    sync_state(&host,&master,&client,&guest);assert(coop_enqueue(&client,&guest,NET_PICKUP,3,0));
    n=coop_packet(&client,&guest,packet);assert(coop_receive(&host,&master,packet,n));assert(master.enemies[0].drop==255);
    n=coop_packet(&host,&master,packet);host.ack_pending=0;assert(coop_receive(&client,&guest,packet,n));
    assert(guest.enemies[0].drop==255&&guest.projectiles[0].life==100);
    assert(guest.enemies[1].drop==255&&guest.enemy_state[1]==(ENEMY_CHARGE|(31<<3)));
    assert(!coop_receive(&client,&guest,packet,n));
    /* Invalid terrain must not partially apply any snapshot fields. */
    n=coop_packet(&host,&master,packet);packet[COOP_SNAPSHOT-GAME_STATUE_BYTES-GAME_FLY_BYTES-1]|=128;
    Game terrain_before=guest;assert(!coop_receive(&client,&guest,packet,n));assert(!memcmp(&guest,&terrain_before,sizeof guest));
    master.room=15;coop_tick(&host,&master);presence(&host,&master,&client,&guest);coop_tick(&client,&guest);
    assert(client.owner==1&&guest.burned[0]==1&&guest.burned[8]==8);
    /* Menus pause the local actor while an online room keeps running. A
     * dead authority must never revive itself by automatically taking loot. */
    game_reset(&master);master.net_mode=1;master.paused=1;
    master.enemies[0]=(Enemy){80,80,32,6,0,0,2,0};master.enemy_state[0]=ENEMY_RECOVER;
    game_update(&master,0);assert(master.enemies[0].decision==1&&master.paused);
    master.health=0;master.enemies[0]=(Enemy){master.x,master.y,32,0,0,0,0,LOOT_HEALTH};
    game_update(&master,0);assert(!master.health&&master.enemies[0].drop);
    game_reset(&master);game_reset(&guest);master.room=guest.room=17;
    coop_reset(&host,&master,0);coop_reset(&client,&guest,1);
    presence(&host,&master,&client,&guest);presence(&client,&guest,&host,&master);
    master.enemies[4]=(Enemy){168,80,46,12,0,0,48,0};master.enemy_state[4]=ENEMY_WINDUP;
    master.projectiles[0]=(Projectile){128,96,7,96,3,0};sync_state(&host,&master,&client,&guest);
    assert(coop_enqueue(&client,&guest,NET_HIT,4,0));n=coop_packet(&client,&guest,packet);
    master.enemy_state[4]=ENEMY_HIDDEN;assert(coop_receive(&host,&master,packet,n));assert(master.enemies[4].hp==10&&master.enemy_state[4]==ENEMY_HIDDEN);
    n=coop_packet(&host,&master,packet);host.ack_pending=0;assert(coop_receive(&client,&guest,packet,n));
    n=coop_packet(&host,&master,packet);packet[14+8*GAME_ENEMIES+2]=8;Game aim_before=guest;
    assert(!coop_receive(&client,&guest,packet,n));assert(!memcmp(&guest,&aim_before,sizeof guest));
    game_reset(&master);game_reset(&guest);master.room=guest.room=19;
    coop_reset(&host,&master,0);coop_reset(&client,&guest,1);
    presence(&host,&master,&client,&guest);presence(&client,&guest,&host,&master);
    master.enemies[3]=(Enemy){152,-9,51,6,2,0,14,0};master.enemy_state[3]=(18<<3)|ENEMY_CHARGE;
    master.projectiles[0]=(Projectile){128,96,7,96,4,0};sync_state(&host,&master,&client,&guest);
    assert(guest.enemies[3].y==-9&&guest.enemy_state[3]==master.enemy_state[3]);
    assert(coop_enqueue(&client,&guest,NET_SHOT,0,2));n=coop_packet(&client,&guest,packet);
    assert(coop_receive(&host,&master,packet,n));assert(master.projectiles[0].reflected&&master.projectiles[0].direction==1);
    n=coop_packet(&host,&master,packet);packet[1]=3;aim_before=guest;
    assert(!coop_receive(&client,&guest,packet,n)&&!memcmp(&guest,&aim_before,sizeof guest));
    game_reset(&master);game_reset(&guest);master.room=guest.room=22;
    coop_reset(&host,&master,0);coop_reset(&client,&guest,1);
    presence(&host,&master,&client,&guest);presence(&client,&guest,&host,&master);
    memset(master.enemies,0,sizeof master.enemies);
    master.enemies[4]=(Enemy){.x=128,.y=80,.kind=36,.hp=4};game_fly_init(&master,4);
    master.invincible=255;for(unsigned frame=0;frame<80;frame++)game_update(&master,0);
    sync_state(&host,&master,&client,&guest);
    Game flyer_before=guest;
    n=coop_packet(&host,&master,packet);packet[COOP_SNAPSHOT-GAME_STATUE_BYTES-1]=17;
    assert(!coop_receive(&client,&guest,packet,n)&&!memcmp(&guest,&flyer_before,sizeof guest));
    n=coop_packet(&host,&master,packet);packet[COOP_SNAPSHOT-GAME_STATUE_BYTES-6]=255;packet[COOP_SNAPSHOT-GAME_STATUE_BYTES-5]=127;
    assert(!coop_receive(&client,&guest,packet,n)&&!memcmp(&guest,&flyer_before,sizeof guest));
    master.room=20;coop_tick(&host,&master);presence(&host,&master,&client,&guest);coop_tick(&client,&guest);
    assert(client.owner==1&&!memcmp(&guest.fly,&flyer_before.fly,sizeof guest.fly));
    master=guest;master.net_mode=0;master.peer_room=255;guest.peer_room=255;
    /* Equal accepted kinematic state continues identically after takeover. */
    for(unsigned frame=0;frame<160;frame++){
        master.invincible=guest.invincible=255;game_update(&master,0);game_update(&guest,0);
        assert(!memcmp(&master.fly,&guest.fly,sizeof master.fly));
        assert(master.enemies[4].x==guest.enemies[4].x&&master.enemies[4].y==guest.enemies[4].y);
    }
    /* A takeover without an initial snapshot rebuilds the encounter and
     * must repaint any previously displayed floor marks. */
    game_reset(&master);master.room=GAME_BURN_ROOM;coop_reset(&host,&master,0);
    host.owner=1;host.have_state=0;host.peer_age=180;master.burned[0]=1;master.room_changed=0;
    coop_tick(&host,&master);assert(host.owner==0&&!master.burned[0]&&master.room_changed);
    game_reset(&master);game_reset(&guest);master.room=guest.room=GAME_STATUE_ROOM;
    coop_reset(&host,&master,0);coop_reset(&client,&guest,1);
    presence(&host,&master,&client,&guest);presence(&client,&guest,&host,&master);
    master.statues[0]=37;master.statues[1]=119;master.statue_freeze=201;
    master.burned[5]=31;sync_state(&host,&master,&client,&guest);
    n=coop_packet(&host,&master,packet);packet[COOP_SNAPSHOT-GAME_STATUE_BYTES]=129;
    Game trap_before=guest;assert(!coop_receive(&client,&guest,packet,n)&&!memcmp(&guest,&trap_before,sizeof guest));
    n=coop_packet(&host,&master,packet);packet[COOP_SNAPSHOT-GAME_FLY_BYTES-GAME_STATUE_BYTES-GAME_BURN_BYTES+5]|=32;
    assert(!coop_receive(&client,&guest,packet,n)&&!memcmp(&guest,&trap_before,sizeof guest));
    master.room=16;coop_tick(&host,&master);presence(&host,&master,&client,&guest);coop_tick(&client,&guest);
    assert(client.owner==1&&guest.statues[0]==37&&guest.statues[1]==119&&guest.statue_freeze==201);
    master=guest;master.net_mode=0;master.peer_room=guest.peer_room=255;
    for(unsigned frame=0;frame<400;frame++){
        master.invincible=guest.invincible=255;game_update(&master,0);game_update(&guest,0);
        assert(!memcmp(master.statues,guest.statues,2));
        assert(!memcmp(master.projectiles,guest.projectiles,sizeof master.projectiles));
        assert(master.statue_freeze==guest.statue_freeze);
    }
    game_reset(&master);game_reset(&guest);master.room=guest.room=GAME_CLEARING_ROOM;
    coop_reset(&host,&master,0);coop_reset(&client,&guest,1);
    presence(&host,&master,&client,&guest);presence(&client,&guest,&host,&master);
    master.burned[13]=1;sync_state(&host,&master,&client,&guest);
    n=coop_packet(&host,&master,packet);packet[COOP_SNAPSHOT-GAME_FLY_BYTES-GAME_STATUE_BYTES-GAME_BURN_BYTES+13]|=2;
    Game marked_before=guest;assert(!coop_receive(&client,&guest,packet,n)&&!memcmp(&marked_before,&guest,sizeof guest));
    master.room=25;coop_tick(&host,&master);presence(&host,&master,&client,&guest);coop_tick(&client,&guest);
    assert(client.owner==1&&guest.burned[13]==1);
    game_reset(&master);master.room=GAME_APPROACH_ROOM;coop_reset(&host,&master,0);
    host.owner=1;host.have_state=0;host.peer_age=180;master.statues[0]=1;master.statue_freeze=255;
    coop_tick(&host,&master);assert(host.owner==0&&master.statues[0]==64&&master.statues[1]==64&&!master.statue_freeze);
    assert(master.enemies[0].kind==41&&master.enemies[1].kind==41&&!master.enemies[2].kind);
    puts("PASS 105-bit terrain validation and handoff, temple unknown-state hazard/encounter reconstruction");
    puts("PASS statue timers, freeze carrier and 45-cell terrain atomic validation and handoff continuation");
    /* Packed records preserve every supported kind, direction, stun and
     * full-byte timer/phase/generation at the highest actor index. */
    game_reset(&master);game_reset(&guest);coop_reset(&host,&master,0);coop_reset(&client,&guest,1);
    presence(&host,&master,&client,&guest);presence(&client,&guest,&host,&master);
    {
        static const uint8_t kinds[]={0,32,33,36,38,39,41,42,43,46,51,58,35,44};
        for(unsigned k=0;k<sizeof kinds;k++)for(unsigned hp=0;hp<=14;hp++)for(unsigned stun=0;stun<=20;stun++)for(unsigned dir=0;dir<4;dir++){
            master.enemies[6]=(Enemy){240,144,kinds[k],hp,dir,stun,17,hp?255:0};
            master.enemy_state[6]=kinds[k]==51?ENEMY_HIDDEN:kinds[k]==58?(31<<3)|ENEMY_CHARGE:0;
            master.generation[6]=k+hp+stun+dir;sync_state(&host,&master,&client,&guest);
        }
        for(unsigned value=0;value<256;value++){
            master.enemies[6]=(Enemy){240,144,58,2,3,20,value,value};
            master.enemy_state[6]=(31<<3)|ENEMY_CHARGE;master.generation[6]=value;
            sync_state(&host,&master,&client,&guest);
        }
        /* Undefined kinds, HP 15 and reserved packed direction/stun bits
         * reject atomically; no low bits may silently alias a valid actor. */
        for(unsigned corrupt=0;corrupt<3;corrupt++){
            n=coop_packet(&host,&master,packet);
            if(corrupt==0)packet[14+6*8+2]=(packet[14+6*8+2]&240)|14;
            else if(corrupt==1)packet[14+6*8+2]|=240;
            else packet[14+6*8+3]|=128;
            Game unchanged=guest;assert(!coop_receive(&client,&guest,packet,n));assert(!memcmp(&unchanged,&guest,sizeof guest));
        }
        for(unsigned k=1;k<sizeof kinds;k++)for(unsigned timer=1;timer<=16;timer++){
            master.enemies[6]=(Enemy){128,112,kinds[k],0,0,0,timer,LOOT_HORN};
            master.enemy_state[6]=ENEMY_DYING;sync_state(&host,&master,&client,&guest);
        }
        for(unsigned k=1;k<sizeof kinds;k++)if(kinds[k]!=46&&kinds[k]!=51&&kinds[k]!=58)for(unsigned timer=1;timer<=48;timer++){
            master.enemies[6]=(Enemy){128,112,kinds[k],2,0,0,timer,255};
            master.enemy_state[6]=ENEMY_APPEAR;sync_state(&host,&master,&client,&guest);
        }
        master.enemies[6]=(Enemy){128,112,32,2,0,0,48,0};master.enemy_state[6]=ENEMY_APPEAR;
        for(unsigned corrupt=0;corrupt<7;corrupt++){
            n=coop_packet(&host,&master,packet);
            if(corrupt<2)packet[14+6*8+4]=corrupt?49:0;
            else if(corrupt==2)packet[14+6*8+3]=1;
            else if(corrupt==3)packet[14+6*8+2]&=15;
            else packet[14+6*8+2]=(packet[14+6*8+2]&240)|(corrupt==4?9:corrupt==5?10:11);
            Game unchanged=guest;assert(!coop_receive(&client,&guest,packet,n));assert(!memcmp(&unchanged,&guest,sizeof guest));
        }
        for(unsigned timer=1;timer<=32;timer++){
            master.enemies[6]=(Enemy){128,112,58,2,0,0,timer,255};master.enemy_state[6]=ENEMY_LEAF_START;
            sync_state(&host,&master,&client,&guest);
        }
        for(unsigned corrupt=0;corrupt<5;corrupt++){
            n=coop_packet(&host,&master,packet);
            if(corrupt<2)packet[14+6*8+4]=corrupt?33:0;
            else if(corrupt==2)packet[14+6*8+3]=1;
            else if(corrupt==3)packet[14+6*8+2]&=15;
            else packet[14+6*8+2]=(packet[14+6*8+2]&240)|1;
            Game unchanged=guest;assert(!coop_receive(&client,&guest,packet,n));assert(!memcmp(&unchanged,&guest,sizeof guest));
        }
        /* State 8 is also a legitimate live flyer animation phase. */
        master.enemies[6]=(Enemy){128,112,36,4,0,0,32,0};master.enemy_state[6]=8;
        sync_state(&host,&master,&client,&guest);
        master.enemies[6]=(Enemy){128,112,32,0,0,0,16,LOOT_HORN};master.enemy_state[6]=ENEMY_DYING;
        for(unsigned corrupt=0;corrupt<4;corrupt++){
            n=coop_packet(&host,&master,packet);
            if(corrupt<2)packet[14+6*8+4]=corrupt?17:0;
            else if(corrupt==2)packet[14+6*8+3]=1;
            else packet[14+6*8+2]|=32;
            Game unchanged=guest;assert(!coop_receive(&client,&guest,packet,n));assert(!memcmp(&unchanged,&guest,sizeof guest));
        }
        assert(COOP_PACKET==128&&COOP_SNAPSHOT==125);
        puts("PASS compact 128-byte transport: all kinds/HP/directions/stun, 256 timer/phase/incarnation values and atomic malformed-record rejection");
    }
    /* The new type-35 flyer carries its live orbit through snapshots and
     * loss of the previous authority, rather than restarting its flight. */
    game_reset(&master);game_reset(&guest);master.room=guest.room=32;
    memset(master.enemies,0,sizeof master.enemies);memset(master.projectiles,0,sizeof master.projectiles);
    master.enemies[3]=(Enemy){100,80,35,2,3,0,0,40};master.fly=(Fly){12345,23456,-180,220,97,15};
    coop_reset(&host,&master,0);coop_reset(&client,&guest,1);
    presence(&host,&master,&client,&guest);presence(&client,&guest,&host,&master);
    sync_state(&host,&master,&client,&guest);assert(!memcmp(&master.fly,&guest.fly,sizeof(Fly))&&guest.enemies[3].kind==35);
    client.peer_age=180;coop_tick(&client,&guest);assert(client.owner==1&&!memcmp(&master.fly,&guest.fly,sizeof(Fly)));
    game_damage_enemy(&guest,3,0);assert(!guest.enemies[3].hp&&(game_defeated(&guest,32)&8));
    puts("PASS live type-35 snapshot, orbit handoff and one-hit kill in room 32");
    game_reset(&master);game_reset(&guest);master.room=guest.room=33;
    memset(master.enemies,0,sizeof master.enemies);memset(master.projectiles,0,sizeof master.projectiles);
    master.enemies[1]=(Enemy){100,80,44,6,0,0,47,0};master.enemy_state[1]=ENEMY_RECOVER;
    coop_reset(&host,&master,0);coop_reset(&client,&guest,1);
    presence(&host,&master,&client,&guest);presence(&client,&guest,&host,&master);
    sync_state(&host,&master,&client,&guest);assert(guest.enemies[1].decision==47&&guest.enemy_state[1]==ENEMY_RECOVER);
    assert(coop_enqueue(&client,&guest,NET_HIT,1,0));n=coop_packet(&client,&guest,packet);
    /* Trust the guest's already-detected rest-window hit after authority moves. */
    master.enemies[1].x=240;master.enemy_state[1]=ENEMY_WALK;
    assert(coop_receive(&host,&master,packet,n)&&master.enemies[1].hp==4);
    assert(coop_receive(&host,&master,packet,n)&&master.enemies[1].hp==4);
    host.ack_pending=0;sync_state(&host,&master,&client,&guest);
    client.peer_age=180;coop_tick(&client,&guest);assert(client.owner==1&&guest.enemies[1].hp==4);
    game_damage_enemy(&guest,1,0);game_damage_enemy(&guest,1,0);
    assert(!guest.enemies[1].hp&&(game_defeated(&guest,33)&2));
    puts("PASS skeleton rest snapshot, trusted hit after authority changes phase, duplicate suppression and takeover in room 33");
    /* Reject early pickup while preserving a partial burst across takeover. */
    game_reset(&master);game_reset(&guest);memset(master.enemies,0,sizeof master.enemies);
    memset(master.projectiles,0,sizeof master.projectiles);master.x=guest.x=40;master.y=guest.y=144;
    master.enemies[0]=(Enemy){128,112,32,0,0,0,12,LOOT_HORN};master.enemy_state[0]=ENEMY_DYING;
    coop_reset(&host,&master,0);coop_reset(&client,&guest,1);
    presence(&host,&master,&client,&guest);presence(&client,&guest,&host,&master);
    sync_state(&host,&master,&client,&guest);guest.coins=0;guest.health=5;
    assert(coop_enqueue(&client,&guest,NET_PICKUP,0,0));n=coop_packet(&client,&guest,packet);
    assert(coop_receive(&host,&master,packet,n)&&host.ack_reward==0&&master.enemies[0].drop==LOOT_HORN);
    assert(coop_receive(&host,&master,packet,n)&&master.enemies[0].decision==12);
    n=coop_packet(&host,&master,packet);assert(coop_receive(&client,&guest,packet,n)&&!guest.coins&&!client.count);
    client.peer_age=180;coop_tick(&client,&guest);assert(client.owner==1&&guest.enemies[0].decision==12);
    for(unsigned frame=0;frame<12;frame++){assert(!game_collect(&guest,0));game_update(&guest,0);}
    assert(guest.enemy_state[0]!=ENEMY_DYING&&game_collect(&guest,0)==LOOT_HORN&&guest.coins==1&&guest.health==5);
    assert(!game_collect(&guest,0));
    puts("PASS all defeat snapshots, live flyer phase 8, malformed timers, early pickup rejection and partial-burst authority takeover");
    game_reset(&master);game_reset(&guest);memset(master.enemies,0,sizeof master.enemies);
    memset(master.projectiles,0,sizeof master.projectiles);master.x=guest.x=40;master.y=guest.y=144;
    master.enemies[0]=(Enemy){128,112,32,6,0,0,37,0};master.enemy_state[0]=ENEMY_APPEAR;
    coop_reset(&host,&master,0);coop_reset(&client,&guest,1);
    presence(&host,&master,&client,&guest);presence(&client,&guest,&host,&master);
    sync_state(&host,&master,&client,&guest);client.peer_age=180;coop_tick(&client,&guest);
    assert(client.owner==1&&guest.enemy_state[0]==ENEMY_APPEAR&&guest.enemies[0].decision==37);
    for(unsigned age=0;age<37;age++){assert(guest.enemy_state[0]==ENEMY_APPEAR);game_update(&guest,0);}
    assert(guest.enemy_state[0]==ENEMY_CHOOSE&&guest.enemies[0].hp==6);
    game_reset(&master);game_reset(&guest);memset(master.enemies,0,sizeof master.enemies);
    master.enemies[0]=(Enemy){128,112,36,4,0,0,0,0};game_enemy_start(&master,0);
    coop_reset(&host,&master,0);coop_reset(&client,&guest,1);
    presence(&host,&master,&client,&guest);presence(&client,&guest,&host,&master);
    sync_state(&host,&master,&client,&guest);
    guest.enemy_state[0]=ENEMY_CHOOSE;guest.enemies[0].decision=0;
    assert(coop_enqueue(&client,&guest,NET_HIT,0,0));n=coop_packet(&client,&guest,packet);
    assert(coop_receive(&host,&master,packet,n)&&master.enemies[0].hp==2&&master.enemy_state[0]!=ENEMY_APPEAR);
    n=coop_packet(&host,&master,packet);assert(coop_receive(&client,&guest,packet,n)&&guest.enemies[0].stun==20);
    puts("PASS all appearance snapshots, malformed records, partial appearance takeover and trusted hit after guest observes readiness");
    game_reset(&master);game_reset(&guest);memset(master.enemies,0,sizeof master.enemies);
    memset(master.projectiles,0,sizeof master.projectiles);master.x=guest.x=40;master.y=guest.y=144;
    master.enemies[0]=(Enemy){128,112,58,2,0,0,19,0};master.enemy_state[0]=ENEMY_LEAF_START;
    coop_reset(&host,&master,0);coop_reset(&client,&guest,1);
    presence(&host,&master,&client,&guest);presence(&client,&guest,&host,&master);
    sync_state(&host,&master,&client,&guest);game_update(&guest,0);assert(guest.enemies[0].decision==19);
    client.peer_age=180;coop_tick(&client,&guest);
    assert(client.owner==1&&guest.enemy_state[0]==ENEMY_LEAF_START&&guest.enemies[0].decision==19);
    for(unsigned age=0;age<19;age++){assert(guest.enemy_state[0]==ENEMY_LEAF_START);game_update(&guest,0);}
    assert(guest.enemy_state[0]==ENEMY_CHOOSE&&guest.enemies[0].hp==2);
    game_reset(&master);game_reset(&guest);memset(master.enemies,0,sizeof master.enemies);
    master.enemies[0]=(Enemy){128,112,58,2,0,0,24,0};master.enemy_state[0]=ENEMY_LEAF_START;
    coop_reset(&host,&master,0);coop_reset(&client,&guest,1);
    presence(&host,&master,&client,&guest);presence(&client,&guest,&host,&master);
    sync_state(&host,&master,&client,&guest);
    assert(coop_enqueue(&client,&guest,NET_HIT,0,0));n=coop_packet(&client,&guest,packet);
    master.enemies[0].x=240;
    assert(coop_receive(&host,&master,packet,n)&&!master.enemies[0].hp&&master.enemy_state[0]==ENEMY_DYING);
    assert(coop_receive(&host,&master,packet,n)&&master.enemies[0].decision==GAME_DEATH_FRAMES);
    puts("PASS leaf startup snapshots, malformed records, guest timer hold and partial-startup takeover");
    /* Last-slot hits remain trusted, rewards stay personal, and takeover
     * carries every original monster and all seven defeat bits. */
    game_reset(&master);game_reset(&guest);master.room=guest.room=20;
    for(uint8_t i=0;i<GAME_ENEMIES;i++){game_spawn(20,i,master.enemies+i);master.generation[i]=1;}
    coop_reset(&host,&master,0);coop_reset(&client,&guest,1);
    presence(&host,&master,&client,&guest);presence(&client,&guest,&host,&master);
    master.enemies[6].hp=2;sync_state(&host,&master,&client,&guest);
    assert(guest.enemies[5].kind==39&&guest.enemies[6].kind==39);
    assert(coop_enqueue(&client,&guest,NET_HIT,6,0));n=coop_packet(&client,&guest,packet);
    master.enemies[6].x=240;assert(coop_receive(&host,&master,packet,n));
    assert(!master.enemies[6].hp&&game_defeated(&master,20)==64);
    assert(coop_receive(&host,&master,packet,n)&&game_defeated(&master,20)==64);
    n=coop_packet(&host,&master,packet);assert(n==COOP_PACKET&&coop_receive(&client,&guest,packet,n));host.ack_pending=0;
    for(unsigned frame=0;frame<GAME_DEATH_FRAMES;frame++)game_update(&master,0);
    master.enemies[6].drop=LOOT_KEY;sync_state(&host,&master,&client,&guest);
    assert(coop_enqueue(&client,&guest,NET_PICKUP,6,0));n=coop_packet(&client,&guest,packet);
    assert(coop_receive(&host,&master,packet,n)&&!master.enemies[6].drop);
    n=coop_packet(&host,&master,packet);assert(coop_receive(&client,&guest,packet,n));
    assert(guest.keys==1&&!master.keys);assert(!coop_receive(&client,&guest,packet,n)&&guest.keys==1);
    master.room=2;coop_tick(&host,&master);presence(&host,&master,&client,&guest);coop_tick(&client,&guest);
    assert(guest.net_mode==1&&game_defeated(&guest,20)==64&&guest.enemies[5].kind==39&&!guest.enemies[6].hp);
    puts("PASS seven-slot snapshots, trusted last-slot hit, duplicate reward suppression and full encounter takeover");
    puts("PASS trusted out-of-position hits, duplicate/reordered traffic, split identities, atomic snapshots, single drop reward, room handoff, reconnect and saved quest facts");
    return 0;
}
