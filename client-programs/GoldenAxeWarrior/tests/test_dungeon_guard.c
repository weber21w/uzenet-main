#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "game/dungeon_combat.h"
uint8_t game_enemy_solid(uint8_t room,int16_t x,int16_t y){(void)room;(void)x;(void)y;return 0;}
void game_award(Game *g,uint8_t loot){assert(loot==LOOT_KEY);++g->keys;}
int main(int argc,char **argv){
    assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);
    for(unsigned d=0;d<4;d++){
        Game g;memset(&g,0,sizeof g);g.enemies[0]=(Enemy){.kind=67,.hp=6,.x=128,.y=112,.direction=d,.decision=32};g.enemy_state[0]=ENEMY_WALK;
        for(unsigned age=0;age<32;age++){
            dungeon_guard_update(&g,0);int x=fgetc(f),y=fgetc(f);assert(x!=EOF&&y!=EOF);
            assert(g.enemies[0].x==x&&g.enemies[0].y==y);
        }
        assert(!g.enemies[0].decision&&!(g.enemy_state[0]>>4));
    }
    for(unsigned i=0;i<6;i++){
        Game g;memset(&g,0,sizeof g);g.x=fgetc(f);g.y=fgetc(f);int d=fgetc(f);assert(d!=EOF);
        g.enemies[0]=(Enemy){.kind=67,.hp=6,.x=128,.y=112,.direction=3};g.enemy_state[0]=ENEMY_WALK;
        dungeon_guard_update(&g,0);assert(g.enemies[0].direction==d);
    }
    for(unsigned heading=0;heading<8;heading++){
        Game g;memset(&g,0,sizeof g);g.enemies[0]=(Enemy){.kind=71,.hp=2,.x=128,.y=80,.decision=7};g.enemy_state[0]=ENEMY_WALK|(heading<<4);
        for(unsigned age=0;age<7;age++){
            dungeon_bat_update(&g,0);int x=fgetc(f),y=fgetc(f);assert(x!=EOF&&y!=EOF);
            assert(g.enemies[0].x==x&&g.enemies[0].y==y);
        }
    }
    for(unsigned d=0;d<4;d++){
        Game g;memset(&g,0,sizeof g);g.enemies[0]=(Enemy){.kind=95,.hp=6,.x=128,.y=112,.direction=d,.decision=16};g.enemy_state[0]=ENEMY_WALK;
        for(unsigned age=0;age<16;age++){
            dungeon_bizarrian_update(&g,0);int x=fgetc(f),y=fgetc(f);assert(x!=EOF&&y!=EOF);assert(g.enemies[0].x==x&&g.enemies[0].y==y);
        }
        assert(!g.enemies[0].decision&&!(g.enemy_state[0]>>4));
    }
    for(unsigned i=0;i<400;i++){
        Game g;memset(&g,0,sizeof g);g.random=fgetc(f);g.x=fgetc(f);g.y=fgetc(f);int mode=fgetc(f);assert(mode!=EOF);
        g.enemies[0]=(Enemy){.kind=95,.hp=6,.x=128,.y=96,.direction=3};g.enemy_state[0]=ENEMY_WALK;
        dungeon_bizarrian_update(&g,0);if(g.enemy_state[0]!=mode){fprintf(stderr,"choice %u seed %u target %d,%d: %u != %d\n",i,g.random,g.x,g.y,g.enemy_state[0],mode);return 1;}
    }
    for(unsigned d=0;d<4;d++){
        Game g;memset(&g,0,sizeof g);g.enemies[0]=(Enemy){.kind=95,.hp=6,.direction=d};g.enemy_state[0]=ENEMY_RECOVER;
        dungeon_bizarrian_update(&g,0);assert(g.enemies[0].direction==fgetc(f)&&g.enemy_state[0]==ENEMY_CHOOSE);
    }
    Game g;memset(&g,0,sizeof g);g.room=15;game_set_defeated(&g,15,31);
    dungeon_room_update(&g);assert(g.enemies[6].drop==LOOT_KEY&&g.enemies[6].x==128&&g.enemies[6].y==96);
    uint8_t generation=g.generation[6];dungeon_room_update(&g);assert(g.generation[6]==generation);
    g.quests|=1;g.enemies[6].drop=0;dungeon_room_update(&g);assert(!g.enemies[6].drop);
    for(unsigned room=0;room<16;room++)if(dungeon_key_receipt(room)){
        memset(&g,0,sizeof g);g.room=room;game_set_defeated(&g,room,room==3?7:31);g.enemy_state[0]=ENEMY_DYING;
        dungeon_room_update(&g);assert(!g.enemies[6].drop);g.enemy_state[0]=ENEMY_CHOOSE;dungeon_room_update(&g);assert(g.enemies[6].drop==LOOT_KEY);
        dungeon_merge_quests(&g,dungeon_key_receipt(room));assert(g.keys==1);dungeon_merge_quests(&g,dungeon_key_receipt(room));assert(g.keys==1);
        g.enemies[6].drop=0;dungeon_room_update(&g);assert(!g.enemies[6].drop);
    }
    memset(&g,0,sizeof g);g.room=3;g.net_mode=2;game_set_defeated(&g,3,7);dungeon_room_update(&g);assert(!g.enemies[6].drop&&!g.quests);
    memset(&g,0,sizeof g);g.room=5;dungeon_geometry_sync(&g);assert(dungeon_collision(5,14,2)==-1);
    game_set_defeated(&g,5,7);dungeon_room_update(&g);assert(g.quests&DUNGEON_GATE_164);assert(dungeon_collision(5,14,2)==0);assert(dungeon_map_tile(&g,78,255)!=255);
    memset(&g,0,sizeof g);g.room=9;dungeon_geometry_sync(&g);assert(dungeon_collision(9,14,12)==-1);
    game_set_defeated(&g,9,31);dungeon_room_update(&g);assert(g.quests&DUNGEON_BRIDGE_181);assert(dungeon_collision(9,14,12)==0);assert(dungeon_map_tile(&g,398,255)!=255);
    assert(fgetc(f)==EOF);fclose(f);puts("PASS 248 source movement fields, 400 bizarrian choices, reversals, three scripted keys, gate and bridge state");return 0;
}
