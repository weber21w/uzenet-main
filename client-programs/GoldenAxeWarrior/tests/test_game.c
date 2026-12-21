#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "game/core.h"
#include "game/save.h"
#include "game/render.h"
uint8_t game_video_pixel(uint16_t x,uint16_t y);
static void run(Game *g,uint8_t buttons,uint16_t frames) {
    while(frames--) {game_update(g,buttons);game_render(g);assert(g->x>=0&&g->x<=256&&g->y>=0&&g->y<=160);}
}
static uint8_t spawn_mask(uint8_t room){
    uint8_t mask=0;Enemy e;
    for(uint8_t slot=0;slot<GAME_ENEMIES;slot++){game_spawn(room,slot,&e);if(e.kind)mask|=1<<slot;}
    return mask;
}
static void picture(Game *g,const char *file) {
    uint16_t x,y;FILE *f=fopen(file,"wb");assert(f);game_render(g);
    fprintf(f,"P6\n256 192\n255\n");
    for(y=0;y<192;y++)for(x=0;x<256;x++) {
        uint8_t v=game_video_pixel(x,y),rgb[3]={(v&7)*255/7,((v>>3)&7)*255/7,(v>>6)*85};
        fwrite(rgb,1,3,f);
    }
    fclose(f);
}
int main(void) {
    Game g;int16_t x,y;uint8_t hp;
    /* Title selection freezes gameplay and requires a fresh confirmation at
     * each level; Continue is unavailable without a valid checkpoint. */
    game_reset(&g);game_video_init();game_title(&g,0);run(&g,0,1);
    picture(&g,"default/.build/native-title.ppm");
    run(&g,RIGHT,30);assert(g.title==1&&g.tick==0&&g.x==136);
    run(&g,DOWN,1);assert(g.menu==1);run(&g,ATTACK,1);
    assert(g.title==2&&g.title_mode==1&&g.menu==1);
    run(&g,ATTACK,10);assert(!g.start_requested);
    run(&g,UP,1);assert(g.menu==2);run(&g,DOWN,1);assert(g.menu==1);
    run(&g,ITEMS,1);assert(g.title==1&&g.menu==1);
    run(&g,ATTACK,1);run(&g,0,1);run(&g,PAUSE,1);
    assert(!g.title&&g.start_requested==(START_NEW|START_NETWORK));
    game_reset(&g);game_title(&g,1);run(&g,0,1);run(&g,ATTACK,1);
    assert(g.title==2&&g.menu==0);run(&g,DOWN,1);run(&g,UP,1);run(&g,ATTACK,1);
    assert(g.start_requested==START_CONTINUE);
    game_reset(&g);game_video_init();picture(&g,"default/.build/native-start.ppm");
    run(&g,LEFT,60);run(&g,UP,20);run(&g,LEFT,90);run(&g,0,50);
    printf("Village route: room %u x %d y %d\n",g.room,g.x,g.y);assert(g.room==2);
    run(&g,DOWN,20);run(&g,LEFT,150);run(&g,0,35);
    printf("Field route: room %u x %d y %d\n",g.room,g.x,g.y);assert(g.room==1);
    picture(&g,"default/.build/native-field.ppm");
    x=g.x;y=g.y;run(&g,PAUSE,1);run(&g,LEFT|ATTACK,100);assert(g.x==x&&g.y==y&&g.paused);
    picture(&g,"default/.build/native-pause.ppm");run(&g,PAUSE,1);assert(!g.paused);
    g.invincible=255;
    run(&g,LEFT,80);run(&g,UP,20);run(&g,LEFT,110);assert(g.room==0);
    picture(&g,"default/.build/native-river.ppm");
    game_reset(&g);run(&g,DOWN,200);y=g.y;run(&g,DOWN,100);assert(g.y==y&&g.room==3);
    /* Controlled combat against a real asset-backed enemy type. */
    game_reset(&g);g.direction=3;
    g.enemies[0]=(Enemy){.x=156,.y=112,.kind=32,.hp=6};
    run(&g,ATTACK,1);run(&g,0,23);assert(g.enemies[0].hp==4);
    /* One swing damages each enemy only once; successive swings kill it. */
    g.enemies[0].x=156;g.enemies[0].y=112;run(&g,ATTACK,1);run(&g,0,24);assert(g.enemies[0].hp==2);
    g.enemies[0].x=156;g.enemies[0].y=112;run(&g,ATTACK,1);run(&g,0,24);assert(!g.enemies[0].hp);
    g.enemies[0].drop=LOOT_HORNS;g.enemies[0].stun=g.enemies[0].decision=0;
    g.x=g.enemies[0].x;g.y=g.enemies[0].y;run(&g,0,1);assert(g.coins==5&&!g.enemies[0].drop);
    g.enemies[1]=(Enemy){.x=g.x,.y=g.y,.kind=32,.hp=6};
    hp=g.health;run(&g,0,1);assert(g.health==hp-4);hp=g.health;run(&g,0,10);assert(g.health==hp);
    g.health=0;picture(&g,"default/.build/native-death.ppm");run(&g,PAUSE,1);assert(g.health==24&&g.room==3&&!g.coins);
    /* Fatal contact starts a personal 90-field presentation before retry. */
    for(unsigned net=0;net<3;net++){
        game_reset(&g);memset(g.enemies,0,sizeof g.enemies);g.x=128;g.y=112;g.health=2;
        g.enemies[0]=(Enemy){128,112,38,2,0,0,32,10};g.enemy_state[0]=ENEMY_WALK;
        g.quests=0x4000;g.visited|=0x80000000UL;game_set_defeated(&g,33,1);
        g.net_mode=net;if(net){g.paused=1;g.dialog=TALK_ITEMS;g.map_open=1;}run(&g,0,1);
        assert(!g.health&&g.death_timer==90&&g.sounds==SFX_DEATH&&!g.attack&&!g.steps);
        x=g.x;y=g.y;
        /* A second actor proves the authority keeps running the battle. */
        g.enemies[1]=(Enemy){80,112,32,6,3,0,16,100};g.enemy_state[1]=ENEMY_WALK;
        run(&g,PAUSE|ATTACK|ITEMS|MAP|LEFT,89);
        assert(!g.health&&g.death_timer==1&&g.x==x&&g.y==y&&!g.dialog&&!g.paused&&!g.map_open);
        assert(g.enemies[1].drop==(net==2?100:11));
        run(&g,PAUSE,1);assert(!g.health&&!g.death_timer);
        run(&g,PAUSE,1);assert(!g.health); /* Held Start cannot skip/retry. */
        run(&g,0,1);run(&g,PAUSE,1);assert(g.health==24&&!g.death_timer);
        if(net)assert(g.quests==0x4000&&(g.visited&0x80000000UL)&&game_defeated(&g,33)==1);
        else assert(!g.quests&&!(g.visited&0x80000000UL)&&!game_defeated(&g,33));
    }
    puts("PASS player defeat: 90 fields, fixed pose/position, one death sound, input lock, fresh retry, solo/owner battle continuation and guest timer");
    {
        uint8_t data[GAME_SAVE_BYTES];Game checkpoint;
        game_reset(&checkpoint);checkpoint.health=13;checkpoint.mana=7;checkpoint.coins=11;
        checkpoint.keys=2;checkpoint.feather=checkpoint.oil=1;checkpoint.quests=1;
        checkpoint.visited=GAME_VISIT(0);game_set_defeated(&checkpoint,33,8);game_save_pack(&checkpoint,data);
        game_reset(&g);g.net_mode=2;g.quests=0x4000;g.visited|=0x80000000UL;
        game_set_defeated(&g,33,1);g.health=0;g.coins=255;
        run(&g,PAUSE,1);assert(g.health==24&&!g.net_mode);
        assert(game_save_restore(&g,data,1));
        assert(g.room==2&&g.checkpoint&&g.health==13&&g.mana==7&&g.coins==11);
        assert(g.keys==2&&g.feather&&g.oil&&g.quests==0x4001);
        assert((g.visited&0x80000001UL)==0x80000001UL&&game_defeated(&g,33)==9);
        Game before=g;data[29]^=1;
        assert(!game_save_restore(&g,data,1)&&!memcmp(&g,&before,sizeof g));
        game_reset(&g);g.net_mode=1;g.quests=0x4000;g.visited|=0x80000000UL;
        game_set_defeated(&g,33,1);g.health=0;run(&g,PAUSE,1);
        assert(!game_save_restore(&g,data,1)&&g.room==3&&g.health==24&&g.quests==0x4000&&game_defeated(&g,33)==1);
    }
    {
        Game boundary;game_reset(&boundary);
        game_set_defeated(&boundary,36,85);game_set_defeated(&boundary,37,42);
        game_set_defeated(&boundary,47,127);
        assert(game_defeated(&boundary,36)==85&&game_defeated(&boundary,37)==42);
        assert(game_defeated(&boundary,47)==127&&!game_defeated(&boundary,0));
    }
    puts("PASS co-op retry: live facts survive, saved facts merge, personal checkpoint stats restore, corrupt-save fallback preserves facts");
    /* Source movement tables: eight pixels in 16 / 32 updates. */
    game_reset(&g);g.x=200;g.y=112;
    g.enemies[0]=(Enemy){.x=136,.y=112,.kind=32,.hp=6,.direction=3,.decision=16};
    g.enemy_state[0]=ENEMY_WALK;run(&g,0,16);assert(g.enemies[0].x==144);
    game_reset(&g);g.x=200;g.y=112;
    g.enemies[0]=(Enemy){.x=136,.y=112,.kind=38,.hp=2,.direction=3,.decision=32};
    g.enemy_state[0]=ENEMY_WALK;run(&g,0,32);assert(g.enemies[0].x==144);
    game_reset(&g);g.x=200;g.y=112;g.random=1;
    g.enemies[0]=(Enemy){.x=136,.y=112,.kind=32,.hp=6,.direction=3,.decision=1};
    g.enemy_state[0]=ENEMY_WALK;run(&g,0,1);
    assert(g.enemy_state[0]==ENEMY_WINDUP&&g.enemies[0].direction==3);
    game_reset(&g);g.x=200;g.y=144;g.random=1;
    g.enemies[0]=(Enemy){.x=136,.y=112,.kind=32,.hp=6,.direction=3,.decision=1};
    g.enemy_state[0]=ENEMY_WALK;run(&g,0,1);assert(g.enemy_state[0]==ENEMY_WALK);
    /* Aimed attack: telegraph for 16 updates, then shoot and recover. */
    game_reset(&g);
    g.enemies[0]=(Enemy){.x=184,.y=112,.kind=32,.hp=6,.direction=2,.decision=16};
    g.enemy_state[0]=ENEMY_WINDUP;
    run(&g,0,15);assert(!g.projectiles[0].life);
    run(&g,0,1);assert(g.projectiles[0].life==128&&g.projectiles[0].y==104&&g.enemy_state[0]==ENEMY_RECOVER);
    run(&g,0,2);assert(g.projectiles[0].x==181);
    hp=g.health;run(&g,0,10);picture(&g,"default/.build/native-projectile.ppm");
    run(&g,0,20);assert(g.health==hp-4&&g.invincible);
    /* Pause freezes shots; blocked shots disappear; transitions clear them. */
    g.projectiles[0]=(Projectile){.x=136,.y=112,.direction=3,.life=80};
    run(&g,PAUSE,1);run(&g,0,20);assert(g.projectiles[0].life==80);
    run(&g,PAUSE,1);assert(!g.paused);
    g.projectiles[0]=(Projectile){.x=136,.y=16,.direction=0,.life=80};
    run(&g,0,1);assert(!g.projectiles[0].life);
    game_reset(&g);g.x=8;g.y=80;
    g.projectiles[0]=(Projectile){.x=200,.y=112,.direction=2,.life=80};
    run(&g,LEFT,5);assert(g.room==2&&!g.projectiles[0].life);
    /* Saturating the bounded pool cannot overwrite an existing shot. */
    game_reset(&g);g.invincible=255;
    for(x=0;x<5;x++) {
        g.enemies[x]=(Enemy){.x=136,.y=112,.kind=32,.hp=6,.direction=3,.decision=1};
        g.enemy_state[x]=ENEMY_WINDUP;
    }
    run(&g,0,1);for(x=0;x<4;x++)assert(g.projectiles[x].life==128);
    game_reset(&g);run(&g,RIGHT,1);assert(g.steps);
    run(&g,ATTACK,1);run(&g,0,5);assert(g.attack);
    game_reset(&g);g.direction=3;
    g.enemies[0]=(Enemy){.x=156,.y=112,.kind=32,.hp=6,.direction=2,.decision=16};
    g.enemy_state[0]=ENEMY_WINDUP;run(&g,ATTACK,1);run(&g,0,18);
    assert(g.enemies[0].hp==4&&g.enemy_state[0]==ENEMY_CHOOSE&&!g.projectiles[0].life);
    /* North/south exits use the room graph and preserve exploration state. */
    game_reset(&g);g.room=1;g.x=64;g.y=24;g.invincible=255;
    run(&g,UP,10);assert(g.room==4&&(g.visited&(1<<4)));
    picture(&g,"default/.build/native-bridge.ppm");
    run(&g,UP,110);printf("North route: room %u x %d y %d\n",g.room,g.x,g.y);
    assert(g.room==5&&(g.visited&(1<<5)));
    picture(&g,"default/.build/native-north.ppm");
    run(&g,MAP,1);x=g.x;y=g.y;run(&g,DOWN|ATTACK,30);
    assert(g.map_open&&g.x==x&&g.y==y);picture(&g,"default/.build/native-map.ppm");
    run(&g,MAP,1);assert(!g.map_open);run(&g,0,1);
    /* Check the reverse gate directly, without steering around the trees. */
    g.x=72;g.y=152;g.steps=0;g.attack=0;g.attack_queued=0;
    run(&g,DOWN,5);assert(g.room==4);
    g.x=64;g.y=152;g.steps=0;run(&g,DOWN,5);assert(g.room==1);
    /* A nonlethal hit splits type 39 once, retaining the child's health. */
    game_reset(&g);g.direction=3;g.can_split=1;
    g.enemies[0]=(Enemy){.x=156,.y=112,.kind=39,.hp=6};
    run(&g,ATTACK,1);run(&g,0,6);
    assert(g.enemies[0].hp==4&&g.enemies[1].hp==6&&!g.can_split);
    /* The stronger shooter's shot moves seven pixels in four updates. */
    game_reset(&g);g.invincible=255;
    g.projectiles[0]=(Projectile){.x=180,.y=112,.direction=2,.life=128,.kind=1};
    run(&g,0,4);assert(g.projectiles[0].x==173);
    g.invincible=0;run(&g,0,24);assert(g.health==14);
    /* Starting shield: all four facing directions block weak shots only. */
    for(x=0;x<4;x++) {
        int16_t sx=136+(x==2?8:x==3?-8:0),sy=112+(x==0?5:x==1?-14:0);
        game_reset(&g);g.direction=x^1;
        g.projectiles[0]=(Projectile){.x=sx,.y=sy,.direction=x,.life=128};
        run(&g,0,1);assert(g.health==24&&g.projectiles[0].reflected);
        assert(g.projectiles[0].direction==(x^1)&&g.projectiles[0].life==9);
        assert(g.sounds&SFX_BLOCK);assert(!g.invincible&&g.x==136&&g.y==112);
        run(&g,0,9);assert(!g.projectiles[0].life&&g.health==24);
        game_reset(&g);g.direction=x;
        g.projectiles[0]=(Projectile){.x=sx,.y=sy,.direction=x,.life=128};
        run(&g,0,1);assert(g.health==20&&!g.attack&&!g.steps&&!g.attack_queued);
        assert(g.x==136+(x==2?-8:x==3?8:0)&&g.y==112+(x==0?-8:x==1?8:0));
        assert(g.invincible==48&&(g.sounds&SFX_HURT)&&!(g.sounds&SFX_BLOCK));
    }
    /* Facing forward cannot shield while attacking or stop a stronger shot. */
    game_reset(&g);g.direction=3;g.attack=20;g.attack_queued=8;
    g.projectiles[0]=(Projectile){.x=144,.y=112,.direction=2,.life=128};
    run(&g,0,1);assert(g.health==20&&g.x==128&&!g.attack&&!g.attack_queued);
    game_reset(&g);g.direction=1;g.steps=3;g.move_direction=3;
    g.projectiles[0]=(Projectile){.x=145,.y=112,.direction=2,.life=128};
    run(&g,0,1);assert(g.health==20&&g.x==128&&!g.steps);
    game_reset(&g);g.direction=3;
    g.projectiles[0]=(Projectile){.x=144,.y=112,.direction=2,.life=128,.kind=1};
    run(&g,0,1);assert(g.health==14&&g.x==128);
    /* Invulnerability prevents a second displacement as well as damage. */
    g.projectiles[0]=(Projectile){.x=136,.y=112,.direction=2,.life=128};
    run(&g,0,1);assert(g.health==14&&g.x==128);
    /* A solid wall stops knockback, and room-edge hits never change rooms. */
    game_reset(&g);g.y=16;
    g.enemies[0]=(Enemy){.x=136,.y=20,.kind=32,.hp=6,.direction=0,.decision=16};
    g.enemy_state[0]=ENEMY_WINDUP;run(&g,0,1);
    assert(g.health==20&&g.y==16&&g.room==3);
    hp=0;
    for(y=32;y<=144&&!hp;y+=8)for(x=32;x<=224&&!hp;x+=8) {
        if(game_solid(3,(x-4)>>3,(y-12)>>3)&&
           !game_solid(3,(x-4)>>3,(y-4)>>3)&&!game_solid(3,(x+4)>>3,(y-4)>>3)) {
            game_reset(&g);g.x=x;g.y=y;
            g.enemies[0]=(Enemy){.x=x,.y=y+4,.kind=32,.hp=6,.direction=0,.decision=16};
            g.enemy_state[0]=ENEMY_WINDUP;run(&g,0,1);
            assert(g.health==20&&g.y==y&&g.x==x);hp=1;
        }
    }
    assert(hp); /* The fixture must actually exercise an interior solid wall. */
    /* Walk through the original village entrances and return through doors. */
    game_reset(&g);g.room=2;g.x=136;g.y=80;g.room_changed=1;
    run(&g,UP,10);assert(g.room==6&&g.x==136&&g.y==152);
    picture(&g,"default/.build/native-services.ppm");
    run(&g,DOWN,5);assert(g.room==2&&g.x==136&&g.y==80);
    g.x=80;g.y=112;g.steps=0;run(&g,UP,15);
    assert(g.room==7&&g.x==136&&g.y==152);
    picture(&g,"default/.build/native-house.ppm");
    run(&g,DOWN,5);assert(g.room==2&&g.x==72&&g.y==112);
    /* Each resident speaks when approached; dialogue freezes play. */
    for(x=0;x<6;x++) {
        static const uint8_t positions[6][4]={{6,104,88,TALK_NORTH},{6,184,88,TALK_SALUM},
            {6,88,72,TALK_CRYSTALS},{7,136,72,TALK_MONSTERS},{7,152,88,TALK_LUCK},{7,40,104,TALK_KING}};
        game_reset(&g);g.room=positions[x][0];g.x=positions[x][1];g.y=positions[x][2];g.direction=0;
        run(&g,ATTACK,1);assert(g.dialog==positions[x][3]&&!g.attack);
        run(&g,LEFT,30);assert(g.x==positions[x][1]&&g.y==positions[x][2]);
        if(x==3)picture(&g,"default/.build/native-dialog.ppm");
        run(&g,ATTACK,1);assert(!g.dialog);
    }
    game_reset(&g);g.room=6;g.x=216;g.y=88;g.direction=0;g.health=5;g.coins=10;game_set_defeated(&g,0,31);
    run(&g,ATTACK,1);assert(g.dialog==TALK_INN);
    run(&g,ATTACK,10);assert(g.health==5); /* A fresh edge must confirm. */
    run(&g,PAUSE,1);assert(!g.dialog&&g.health==5&&!g.paused);
    run(&g,ATTACK,1);run(&g,0,1);run(&g,ATTACK,1);
    assert(g.health==24&&g.coins==10&&g.dialog==TALK_RESTED&&!game_defeated(&g,0));
    picture(&g,"default/.build/native-inn.ppm");
    game_reset(&g);g.room=6;g.x=136;g.y=72;g.direction=0;
    run(&g,ATTACK,1);assert(g.dialog==TALK_SAVE&&!g.save_requested);
    run(&g,0,1);run(&g,ATTACK,1);assert(g.save_requested);
    /* Versioned saves preserve progress and reject every one-byte corruption. */
    {
        uint8_t data[GAME_SAVE_BYTES],i;Game restored,before;
        g.health=19;g.mana=7;g.coins=47;g.visited=GAME_VISITED_MASK;
        for(unsigned room=0;room<GAME_ROOM_COUNT;room++)game_set_defeated(&g,room,(room*7+21)&spawn_mask(room));
        g.keys=3;g.feather=g.oil=1;
        game_save_pack(&g,data);game_reset(&restored);
        assert(game_save_unpack(&restored,data));
        assert(restored.room==2&&restored.x==136&&restored.y==80&&restored.health==19);
        assert(restored.coins==47&&restored.mana==7&&restored.visited==GAME_VISITED_MASK);
        assert(!memcmp(g.defeated,restored.defeated,sizeof g.defeated));
        assert(!restored.dialog&&!restored.save_requested);
        assert(restored.keys==3&&restored.feather&&restored.oil&&restored.checkpoint);
        before=restored;
        for(i=0;i<GAME_SAVE_BYTES;i++) {
            data[i]^=1;assert(!game_save_unpack(&restored,data));data[i]^=1;
            assert(!memcmp(&restored,&before,sizeof(Game)));
        }
        data[0]=12;assert(!game_save_unpack(&restored,data));
        /* Exercise packed fields across every byte boundary and item flag. */
        for(unsigned hp=1;hp<=24;hp++)for(unsigned mp=0;mp<=24;mp++)for(unsigned flags=0;flags<8;flags++){
            g.health=hp;g.mana=mp;g.feather=flags&1;g.oil=(flags>>1)&1;g.apple=(flags>>2)&1;
            for(unsigned room=0;room<GAME_ROOM_COUNT;room++)game_set_defeated(&g,room,(hp+mp+room)&spawn_mask(room));
            g.quests=0xa55a;game_save_pack(&g,data);assert(game_save_unpack(&restored,data));
            assert(restored.health==hp&&restored.mana==mp&&restored.feather==g.feather&&restored.oil==g.oil&&restored.apple==g.apple&&restored.quests==0xa55a);
            assert(!memcmp(g.defeated,restored.defeated,sizeof g.defeated));
        }
        /* Empty original actor slots need no checkpoint bits. */
        for(unsigned room=0;room<GAME_ROOM_COUNT;room++)game_set_defeated(&g,room,GAME_ENEMY_MASK);
        g.keys=g.coins=255;game_save_pack(&g,data);assert(game_save_unpack(&restored,data));
        assert(restored.keys==255&&restored.coins==255);
        for(unsigned room=0;room<GAME_ROOM_COUNT;room++)assert(game_defeated(&restored,room)==spawn_mask(room));
#if GAME_ROOM_COUNT < 32
        g.visited=1UL<<GAME_ROOM_COUNT;game_save_pack(&g,data);assert(!game_save_valid(data));
#endif
        g.visited=0;g.health=25;game_save_pack(&g,data);assert(!game_save_valid(data));
        g.health=0;game_save_pack(&g,data);assert(!game_save_valid(data));
        g.health=24;g.mana=25;game_save_pack(&g,data);assert(!game_save_valid(data));
    }
    /* Changing one packed room must never overwrite a neighboring room. */
    {
        uint8_t expected[GAME_ROOM_COUNT]={0};memset(g.defeated,0,sizeof g.defeated);
        for(unsigned room=0;room<GAME_ROOM_COUNT;room++)for(unsigned mask=0;mask<=GAME_ENEMY_MASK;mask++){
            game_set_defeated(&g,room,mask);expected[room]=mask;
            for(unsigned other=0;other<GAME_ROOM_COUNT;other++)assert(game_defeated(&g,other)==expected[other]);
        }
    }
    game_reset(&g);g.coins=47;run(&g,PAUSE,1);run(&g,MAP,1);
    assert(g.dialog==TALK_TITLE&&g.paused);
    run(&g,PAUSE,1);assert(!g.dialog&&g.paused&&g.coins==47);
    run(&g,MAP,1);run(&g,ATTACK,1);
    assert(g.start_requested==START_TITLE&&g.room==3&&g.coins==47&&!g.dialog);
    /* Buying is atomic, counts are bounded, and a held confirm cannot buy twice. */
    game_reset(&g);g.room=6;g.x=40;g.y=88;g.direction=0;g.coins=59;
    run(&g,ATTACK,1);assert(g.dialog==TALK_SHOP);
    run(&g,0,1);run(&g,ATTACK,1);assert(g.dialog==TALK_POOR&&g.coins==59&&!g.keys);
    run(&g,0,1);run(&g,ATTACK,1);g.coins=255;
    run(&g,0,1);run(&g,ATTACK,1);assert(g.dialog==TALK_BOUGHT&&g.keys==1&&g.coins==195);
    run(&g,ATTACK,20);assert(g.keys==1&&g.coins==195);
    run(&g,0,1);run(&g,ATTACK,1);run(&g,DOWN,1);run(&g,ATTACK,1);
    assert(g.feather&&g.coins==135&&g.dialog==TALK_BOUGHT);
    run(&g,0,1);run(&g,ATTACK,1);run(&g,0,1);run(&g,ATTACK,1);
    assert(g.dialog==TALK_FULL&&g.coins==135);
    run(&g,0,1);run(&g,ATTACK,1);run(&g,DOWN,1);
    picture(&g,"default/.build/native-shop.ppm");run(&g,ATTACK,1);
    assert(g.oil&&g.coins==5);
    run(&g,ITEMS,1);assert(!g.dialog);
    run(&g,0,1);run(&g,ITEMS,1);assert(g.dialog==TALK_ITEMS);
    picture(&g,"default/.build/native-inventory.ppm");
    x=g.x;y=g.y;run(&g,LEFT,20);assert(g.x==x&&g.y==y);
    run(&g,DOWN,1);run(&g,ATTACK,1);assert(g.dialog==TALK_OUTDOORS&&g.feather);
    run(&g,ITEMS,1);g.room=1;g.x=136;g.y=112;g.health=13;g.attack=0;
    run(&g,0,1);run(&g,ITEMS,1);run(&g,DOWN,1);run(&g,ATTACK,1);
    assert(g.dialog==TALK_FEATHER);run(&g,PAUSE,1);assert(g.feather&&g.room==1);
    run(&g,ITEMS,1);run(&g,DOWN,1);run(&g,ATTACK,1);run(&g,0,1);run(&g,ATTACK,1);
    assert(!g.feather&&g.room==3&&g.health==13&&g.coins==5);
    g.checkpoint=1;g.feather=1;g.attack=0;run(&g,0,1);
    run(&g,ITEMS,1);run(&g,DOWN,1);run(&g,ATTACK,1);run(&g,0,1);run(&g,ATTACK,1);
    assert(g.room==2&&!g.feather&&g.x==136&&g.y==80&&g.health==13);
    game_reset(&g);g.coins=254;g.enemies[0]=(Enemy){.x=136,.y=112,.kind=32,.drop=LOOT_HORNS};
    run(&g,0,1);assert(g.coins==255);
    g.dialog=TALK_SHOP;g.keys=255;g.menu=0;run(&g,ATTACK,1);
    assert(g.dialog==TALK_FULL&&g.coins==255&&g.keys==255);
    /* Newly extracted areas use the same original collision and combat. */
    assert(game_neighbor(0,2)==8&&game_neighbor(8,3)==0);
    assert(game_neighbor(4,3)==9&&game_neighbor(9,2)==4&&game_neighbor(9,1)==2);
    game_reset(&g);g.room=0;g.x=24;g.y=24;g.invincible=255;
    run(&g,LEFT,45);assert(g.room==8&&(g.visited&(1<<8)));
    picture(&g,"default/.build/native-west-road.ppm");
    assert(g.enemies[0].kind==38&&g.enemies[3].kind==39);
    run(&g,RIGHT,65);assert(g.room==0);
    game_reset(&g);g.room=4;g.x=240;g.y=24;g.invincible=255;
    run(&g,RIGHT,40);assert(g.room==9&&(g.visited&(1<<9)));
    picture(&g,"default/.build/native-east-bridge.ppm");
    assert(g.enemies[0].kind==38&&g.enemies[1].kind==38);
    run(&g,LEFT,60);assert(g.room==4);
    game_reset(&g);g.room=5;g.x=24;g.y=24;g.invincible=255;
    run(&g,LEFT,45);assert(g.room==10&&(g.visited&(1<<10)));
    assert(g.enemies[0].kind==33&&g.enemies[1].kind==33&&g.enemies[2].kind==33);
    picture(&g,"default/.build/native-west-north.ppm");run(&g,RIGHT,65);assert(g.room==5);
    /* Rewards are distinct, capped, personal, and never revive a corpse. */
    game_reset(&g);g.health=g.mana=5;g.coins=10;
    game_award(&g,LOOT_HORN);assert(g.coins==11&&g.health==5&&g.mana==5);
    game_award(&g,LOOT_HORNS);assert(g.coins==16&&g.health==5);
    game_award(&g,LOOT_HEALTH);assert(g.health==13&&g.coins==16);
    game_award(&g,LOOT_FULL_HEALTH);assert(g.health==24);
    game_award(&g,LOOT_MAGIC);assert(g.mana==13&&g.health==24);
    game_award(&g,LOOT_MAGIC);game_award(&g,LOOT_MAGIC);assert(g.mana==24);
    for(unsigned i=0;i<5;i++)g.enemies[i]=(Enemy){.x=40+40*i,.y=88,.drop=LOOT_HORN+i,.stun=1,.decision=104};
    picture(&g,"default/.build/native-loot.ppm");
    g.health=0;game_award(&g,LOOT_FULL_HEALTH);assert(!g.health);
    /* Exhaust every table bucket rather than expecting a guaranteed drop. */
    for(unsigned kind=0;kind<7;kind++)for(unsigned r=0;r<256;r++){
        static const uint8_t kinds[]={32,33,38,39,41,42,58,43};
        static const uint8_t table[3][16]={{32,8,32,8,20,10,32,9,32,9,20,12,0,0,0,0},{32,10,32,8,0,0,32,10,15,11,32,12,0,0,0,0},{32,8,15,9,20,10,10,11,20,12,8,13,0,14,20,8}};
        unsigned at=(r>>5)*2,group=kind<4?kind/2:2;assert(game_loot(kinds[kind],r)==((r&31)<table[group][at]?table[group][at+1]:0));
    }
    game_reset(&g);g.random=195;g.enemies[0]=(Enemy){.x=200,.y=112,.kind=32,.hp=2};
    game_damage_enemy(&g,0,0);assert(g.enemies[0].drop==LOOT_HORNS);
    run(&g,0,GAME_DEATH_FRAMES);
    run(&g,0,359);assert(g.enemies[0].drop);run(&g,0,1);assert(!g.enemies[0].drop);
    game_reset(&g);g.room=5;g.x=112;g.y=24;g.invincible=255;
    run(&g,UP,45);assert(g.room==11&&(g.visited&(1<<11)));
    assert(g.enemies[0].kind==41&&g.enemies[0].hp==8&&g.enemies[3].kind==42&&g.enemies[3].hp==12);
    picture(&g,"default/.build/native-north-woods.ppm");run(&g,DOWN,65);assert(g.room==5);
    for(unsigned kind=41;kind<=42;kind++)for(unsigned d=0;d<4;d++){
        game_reset(&g);g.room=1;g.x=200;g.y=144;
        g.enemies[0]=(Enemy){.x=136,.y=112,.kind=kind,.hp=8,.direction=d,.decision=kind==41?16:8};
        g.enemy_state[0]=ENEMY_WALK;run(&g,0,kind==41?16:8);
        assert(g.enemies[0].x==136+(d==2?-8:d==3?8:0)&&g.enemies[0].y==112+(d==0?-8:d==1?8:0));
    }
    game_reset(&g);g.enemies[0]=(Enemy){.x=200,.y=112,.kind=42,.hp=12,.direction=2,.decision=16};
    g.enemy_state[0]=ENEMY_WINDUP;run(&g,0,15);assert(!g.projectiles[0].life);
    run(&g,0,1);assert(g.projectiles[0].kind==2&&g.projectiles[0].life==128&&g.enemies[0].decision==16&&g.projectiles[0].y==104);
    game_reset(&g);g.direction=3;g.projectiles[0]=(Projectile){.x=160,.y=112,.direction=2,.life=100,.kind=2};
    run(&g,0,12);assert(g.health==12&&!g.projectiles[0].reflected);
    game_reset(&g);g.enemies[0]=(Enemy){.x=80,.y=112,.kind=41,.hp=8,.direction=3,.decision=16};
    g.enemy_state[0]=ENEMY_WALK;g.projectiles[0]=(Projectile){.x=160,.y=112,.direction=3,.life=100};
    game_award(&g,LOOT_FREEZE);assert(g.enemies[0].drop==255&&!game_collect(&g,0));
    run(&g,0,10);assert(g.enemies[0].x==80&&g.enemies[0].decision==16&&g.projectiles[0].x>160);
    game_damage_enemy(&g,0,3);run(&g,0,2);assert(g.enemies[0].x==80&&g.enemies[0].hp==6&&g.enemies[0].drop==243);
    run(&g,0,243);assert(!g.enemies[0].drop&&g.enemies[0].x==80);run(&g,0,3);assert(g.enemies[0].x==81);
    game_reset(&g);g.enemies[0]=(Enemy){.x=136,.y=112,.kind=41,.hp=8};game_award(&g,LOOT_FREEZE);
    run(&g,0,1);assert(g.health==16); /* Frozen bodies remain dangerous. */
    game_reset(&g);g.room=5;g.x=240;g.y=24;g.invincible=255;
    run(&g,RIGHT,45);assert(g.room==12&&g.enemies[0].kind==38&&g.enemies[2].kind==33);
    picture(&g,"default/.build/native-north-east.ppm");run(&g,LEFT,65);assert(g.room==5);
    game_reset(&g);g.room=10;g.x=24;g.y=24;g.invincible=255;
    run(&g,LEFT,45);assert(g.room==13&&g.enemies[0].kind==41&&g.enemies[1].kind==58);
    picture(&g,"default/.build/native-north-west-road.ppm");run(&g,RIGHT,65);assert(g.room==10);
    game_reset(&g);g.room=1;g.x=200;g.y=144;
    g.enemies[0]=(Enemy){.x=80,.y=112,.kind=58,.hp=2,.direction=3,.decision=8};
    g.enemy_state[0]=ENEMY_CHARGE|(31<<3);run(&g,0,8);assert(g.enemies[0].x==88);
    assert((g.enemy_state[0]>>3)==30&&g.enemies[0].decision==8);
    game_award(&g,LOOT_FREEZE);run(&g,0,10);assert(g.enemies[0].x==88&&(g.enemy_state[0]>>3)==30);
    g.random=3;game_damage_enemy(&g,0,3);assert(!g.enemies[0].hp&&g.enemies[0].drop==LOOT_FREEZE);
    /* Both connected new screens retain native collision, spawning and banks. */
    game_reset(&g);g.room=13;g.x=24;g.y=64;g.invincible=255;
    run(&g,LEFT,45);assert(g.room==14&&(g.visited&(1u<<14)));
    assert(g.enemies[0].kind==33&&g.enemies[2].kind==39);
    picture(&g,"default/.build/native-west-lanes.ppm");
    run(&g,RIGHT,65);assert(g.room==13);
    game_reset(&g);g.room=14;g.x=224;g.y=24;g.invincible=255;
    run(&g,UP,45);assert(g.room==15&&(g.visited&(1u<<15)));
    assert(g.enemies[0].kind==33&&g.enemies[3].kind==39);
    picture(&g,"default/.build/native-graveyard.ppm");
    /* Overlays, sprites and font glyphs must all use the active tile window. */
    run(&g,MAP,1);picture(&g,"default/.build/native-graveyard-map.ppm");run(&g,0,1);run(&g,MAP,1);
    run(&g,ITEMS,1);picture(&g,"default/.build/native-graveyard-items.ppm");run(&g,0,1);run(&g,ITEMS,1);
    run(&g,DOWN,65);assert(g.room==14);
    picture(&g,"default/.build/native-graveyard-return.ppm");
    game_title(&g,0);game_render(&g);picture(&g,"default/.build/native-return-title.ppm");
    game_reset(&g);g.room=15;g.x=240;g.y=96;g.invincible=255;
    run(&g,RIGHT,45);assert(g.room==16&&(g.visited&(1UL<<16)));
    assert(g.enemies[0].kind==43&&g.enemies[0].hp==14&&g.enemies[3].kind==41);
    picture(&g,"default/.build/native-graveyard-east.ppm");
    run(&g,LEFT,65);assert(g.room==15);
    game_reset(&g);g.room=GAME_BURN_ROOM;g.x=40;g.y=112;g.invincible=255;
    memset(g.enemies,0,sizeof g.enemies);
    g.enemies[0]=(Enemy){.x=152,.y=128,.kind=43,.hp=14,.direction=1};g.enemy_state[0]=ENEMY_WALK;
    for(unsigned seed=0;seed<256;seed++)if((uint8_t)(seed*109+89)==224)g.random=seed;
    uint8_t slot=game_burn_slot(g.room,152,128);assert(slot<GAME_BURN_CELLS);
    game_update(&g,0);assert(g.enemy_state[0]==ENEMY_WINDUP&&g.enemies[0].decision==32);
    assert(g.burned[slot>>3]&(1<<(slot&7)));assert(g.room_changed);
    game_update(&g,0);assert(g.room_changed); /* Redraw survives updates until consumed. */
    game_render(&g);assert(!g.room_changed);picture(&g,"default/.build/native-ground-marks.ppm");
    run(&g,0,31);assert(g.enemy_state[0]==ENEMY_RECOVER&&g.enemies[0].decision==16);
    for(unsigned i=0;i<4;i++)assert(!g.projectiles[i].life);
    game_award(&g,LOOT_FREEZE);run(&g,0,10);assert(g.enemies[0].decision==16);
    g.enemies[0].drop=0;run(&g,0,16);assert(g.enemy_state[0]==ENEMY_CHOOSE);
    /* Every source-selected outcome, including the rare key, is retained. */
    for(unsigned random=0;random<256;random++)assert(game_loot(43,random)==(random<160?LOOT_MAGIC:random==192?LOOT_KEY:0));
    for(unsigned keys=0;keys<256;keys++) {g.keys=keys;game_award(&g,LOOT_KEY);assert(g.keys==(keys<99?keys+1:keys));}
    /* Ground marks are transient and do not alter terrain collision. */
    g.x=24;g.y=96;g.steps=0;run(&g,LEFT,45);assert(g.room==15);
    for(unsigned i=0;i<GAME_BURN_BYTES;i++)assert(!g.burned[i]);
    game_reset(&g);g.room=9;g.x=240;g.y=104;g.invincible=255;
    run(&g,RIGHT,45);assert(g.room==17&&(g.visited&(1UL<<17))&&g.enemies[4].kind==46);
    picture(&g,"default/.build/native-east-river.ppm");
    memset(g.enemies,0,sizeof g.enemies);memset(g.projectiles,0,sizeof g.projectiles);
    g.x=56;g.y=112;g.steps=0;run(&g,UP,80);assert(g.x==56&&g.y==88);
    g.x=152;g.y=72;g.steps=0;run(&g,UP,20);assert(g.y<64);
    /* All eight source aim octants retain their signed 8.8 displacement. */
    for(unsigned dir=0;dir<8;dir++){
        game_reset(&g);g.x=40;g.y=24;
        g.projectiles[0]=(Projectile){128,96,dir,96,3,0};run(&g,0,16);
        int16_t vx=(dir&1)?354:146,vy=(dir&1)?146:354;if(dir&4)vx=-vx;if(!(dir&2))vy=-vy;
        assert(g.projectiles[0].x==128+(((int32_t)vx*16)>>8));
        assert(g.projectiles[0].y==96+(((int32_t)vy*16)>>8)&&g.projectiles[0].life==80);
    }
    game_reset(&g);g.projectiles[0]=(Projectile){136,112,0,96,3,0};run(&g,0,1);assert(g.health==12);
    /* The creature cannot hurt or be hit in its hidden/shadow phases. */
    for(unsigned state=ENEMY_HIDDEN;state<=ENEMY_SINK;state++){
        game_reset(&g);g.room=17;g.x=168;g.y=80;g.direction=0;
        g.enemies[0]=(Enemy){168,80,46,12,0,0,100,0};g.enemy_state[0]=state;
        run(&g,ATTACK,1);run(&g,0,18);assert(g.enemies[0].hp==12&&g.health==24);
    }
    game_reset(&g);g.room=17;g.x=56;g.y=112;g.invincible=255;
    g.enemies[0]=(Enemy){168,80,46,12,0,0,32,0};g.enemy_state[0]=ENEMY_RISE;
    run(&g,0,32);assert(g.enemy_state[0]==ENEMY_WINDUP&&g.enemies[0].decision==48);
    picture(&g,"default/.build/native-river-emerge.ppm");
    run(&g,0,48);assert(g.enemy_state[0]==ENEMY_RECOVER&&g.enemies[0].decision==48);
    assert(g.projectiles[0].kind==3&&g.projectiles[0].life==96&&g.projectiles[0].direction==7);
    run(&g,0,48);assert(g.enemy_state[0]==ENEMY_SINK&&g.enemies[0].decision==32);
    run(&g,0,32);assert(g.enemy_state[0]==ENEMY_HIDDEN&&g.enemies[0].decision>=96&&g.enemies[0].decision<=127);
    g.enemy_state[0]=ENEMY_WINDUP;g.enemies[0].decision=20;game_award(&g,LOOT_FREEZE);run(&g,0,10);
    assert(g.enemies[0].decision==20);game_damage_enemy(&g,0,0);assert(g.enemies[0].hp==10&&g.enemy_state[0]==ENEMY_WINDUP&&g.enemies[0].decision==20);
    game_reset(&g);g.room=17;g.x=56;g.y=112;g.tick=7;
    g.enemies[0]=(Enemy){0,0,46,12,0,0,0,0};g.enemy_state[0]=ENEMY_HIDDEN;
    for(unsigned seed=0;seed<256;seed++)if((uint8_t)(seed*109+89)==58)g.random=seed;
    run(&g,0,1);assert(g.enemies[0].x==168&&g.enemies[0].y==80&&g.enemy_state[0]==ENEMY_RISE);
    for(unsigned random=0;random<256;random++){
        static const uint8_t table[16]={32,10,32,10,32,10,0,0,20,11,32,12,10,12,0,0};unsigned at=(random>>5)*2;
        assert(game_loot(46,random)==((random&31)<table[at]?table[at+1]:0));
    }
    puts("PASS river route/water gating, surfacing cycle, shadow immunity, freeze/hurt pause, eight aimed-shot octants and loot");
    game_reset(&g);g.room=17;g.x=240;g.y=104;g.invincible=255;
    run(&g,RIGHT,45);assert(g.room==18&&(g.visited&(1UL<<18)));
    assert(g.enemies[0].kind==32&&g.enemies[1].kind==32&&g.enemies[2].kind==32&&g.enemies[3].kind==46&&!g.enemies[4].kind);
    assert(game_neighbor(18,2)==17&&game_neighbor(18,3)==19);
    assert(game_water_site(18,73)&&!game_water_site(17,73));
    assert(!game_water_site(18,75)&&game_water_site(17,75));
    assert(!game_water_site(0,73)&&!game_water_site(GAME_ROOM_COUNT,73));
    picture(&g,"default/.build/native-river-grove.ppm");
    memset(g.enemies,0,sizeof g.enemies);g.x=184;g.y=104;g.steps=0;
    run(&g,UP,45);assert(g.room==18&&g.y<=40);
    run(&g,DOWN,45);assert(g.y>=96);
    g.x=56;g.y=104;g.steps=0;run(&g,UP,45);assert(g.y>=88);
    assert(game_solid(18,7,8)&&!game_shot_solid(18,7,8));
    g.enemies[3]=(Enemy){.kind=46,.hp=12};g.enemy_state[3]=ENEMY_HIDDEN;
    g.tick=2;g.x=56;g.y=112;
    for(unsigned seed=0;seed<256;seed++)if((uint8_t)(seed*109+89)==57)g.random=seed;
    run(&g,0,1);assert(g.enemy_state[3]==ENEMY_RISE&&g.enemies[3].x==152&&g.enemies[3].y==80);
    g.x=24;g.y=104;g.steps=0;run(&g,LEFT,45);assert(g.room==17);
    puts("PASS river grove traversal/return, source encounter, bridge/water gating and independent surfacing sites");
    game_reset(&g);g.room=18;g.x=240;g.y=104;g.invincible=255;
    run(&g,RIGHT,45);assert(g.room==19&&(g.visited&(1UL<<19)));
    assert(g.enemies[0].kind==38&&g.enemies[1].kind==46&&g.enemies[2].kind==46&&g.enemies[3].kind==51&&g.enemies[4].kind==38);
    picture(&g,"default/.build/native-sea-coast.ppm");
    g.x=24;g.y=104;g.steps=0;run(&g,LEFT,45);assert(g.room==18);
    {
        FILE *f=fopen("default/.build/leap_reference.bin","rb");assert(f);
        uint8_t header[8];assert(fread(header,1,8,f)==8&&!memcmp(header,"GAWJMP1\0",8));
        for(unsigned variant=0;variant<4;variant++){
            game_reset(&g);memset(g.enemies,0,sizeof g.enemies);
            g.room=19;g.x=40;g.y=144;g.invincible=255;
            g.enemies[0]=(Enemy){152,96,51,6,variant,0,32,0};g.enemy_state[0]=(1<<3)|ENEMY_CHARGE;
            int16_t px=152,py=96;
            for(unsigned n=1;n<=32;n++){
                uint8_t coords[4];assert(fread(coords,1,4,f)==4);
                int16_t ex=(int16_t)(coords[0]|(uint16_t)coords[1]<<8),ey=(int16_t)(coords[2]|(uint16_t)coords[3]<<8);
                memset(g.projectiles,0,sizeof g.projectiles);run(&g,0,1);
                assert(g.enemies[0].x==ex&&g.enemies[0].y==ey);
                if(n==17)assert(g.projectiles[0].kind==4&&g.projectiles[0].life==96&&g.projectiles[0].x==px&&g.projectiles[0].y==py-4);
                else assert(!g.projectiles[0].life);
                px=ex;py=ey;
                if(variant==2&&n==16)picture(&g,"default/.build/native-sea-jumper.ppm");
            }
            run(&g,0,1);assert((g.enemy_state[0]&7)==ENEMY_SINK&&g.enemies[0].decision==30);
            uint8_t state=g.enemy_state[0];g.enemies[0].drop=10;run(&g,0,10);
            assert(g.enemy_state[0]==state&&g.enemies[0].decision==30);
            game_damage_enemy(&g,0,variant^1);assert(g.enemies[0].hp==4&&g.enemies[0].direction==variant);
            run(&g,0,20);assert(g.enemy_state[0]==state&&g.enemies[0].x==px&&g.enemies[0].y==py);
        }
        assert(fgetc(f)==EOF);fclose(f);
    }
    {
        FILE *f=fopen("default/.build/leap_phases.bin","rb");assert(f);
        game_reset(&g);memset(g.enemies,0,sizeof g.enemies);g.room=19;g.x=40;g.y=144;g.invincible=255;
        g.enemies[0]=(Enemy){152,96,51,6,2,0,27,0};g.enemy_state[0]=ENEMY_RISE;
        for(unsigned n=0;n<=90;n++){
            uint8_t source[4];assert(fread(source,1,4,f)==4);
            assert((g.enemy_state[0]&7)==source[0]&&(g.enemy_state[0]>>3)==source[1]);
            assert(g.enemies[0].x==source[2]&&g.enemies[0].y==source[3]);
            if(n<90)run(&g,0,1);
        }
        assert(fgetc(f)==EOF);fclose(f);
    }
    game_reset(&g);memset(g.enemies,0,sizeof g.enemies);g.room=19;g.x=40;g.y=144;g.tick=7;
    g.enemies[0]=(Enemy){0,0,51,6,0,0,0,0};g.enemy_state[0]=ENEMY_HIDDEN;
    assert(game_jump_site(19,59)==15&&!game_jump_site(18,59)&&!game_jump_site(19,0));
    for(unsigned seed=0;seed<256;seed++)if((uint8_t)(seed*109+89)==43)g.random=seed;
    run(&g,0,1);assert((g.enemy_state[0]&7)==ENEMY_RISE&&g.enemies[0].x==184&&g.enemies[0].y==64&&g.enemies[0].decision==26);
    g.enemies[0]=(Enemy){152,32,51,6,2,0,32,0};g.enemy_state[0]=ENEMY_CHARGE;
    run(&g,0,18);assert(g.enemies[0].y==-9);
    picture(&g,"default/.build/native-sea-leap.ppm");
    for(unsigned phase=ENEMY_HIDDEN;phase<=ENEMY_SINK;phase++){
        game_reset(&g);memset(g.enemies,0,sizeof g.enemies);g.room=19;g.x=152;g.y=112;g.direction=0;
        g.enemies[0]=(Enemy){152,96,51,6,2,0,20,255};g.enemy_state[0]=phase;
        run(&g,ATTACK,1);run(&g,0,18);assert(g.enemies[0].hp==6&&g.health==24);
    }
    game_reset(&g);memset(g.enemies,0,sizeof g.enemies);g.room=19;g.x=152;g.y=112;g.direction=0;
    g.enemies[0]=(Enemy){152,96,51,6,2,0,32,255};g.enemy_state[0]=ENEMY_CHARGE;
    run(&g,ATTACK,1);run(&g,0,18);assert(g.enemies[0].hp==4&&g.enemies[0].direction==2);
    for(unsigned direction=0;direction<8;direction++){
        game_reset(&g);memset(g.enemies,0,sizeof g.enemies);g.room=19;g.x=40;g.y=144;
        g.projectiles[0]=(Projectile){128,96,direction,96,4,0};run(&g,0,16);
        int16_t vx=(direction&1?295:122)*(direction&4?-1:1),vy=(direction&1?122:295)*(direction&2?1:-1);
        assert(g.projectiles[0].life==80&&g.projectiles[0].x==128+(((int32_t)vx*16)>>8)&&g.projectiles[0].y==96+(((int32_t)vy*16)>>8));
    }
    game_reset(&g);g.direction=3;g.projectiles[0]=(Projectile){144,112,5,96,4,0};run(&g,0,1);
    assert(g.health==24&&g.projectiles[0].reflected&&g.projectiles[0].direction==3&&(g.sounds&SFX_BLOCK));
    game_reset(&g);g.direction=2;g.projectiles[0]=(Projectile){144,112,5,96,4,0};run(&g,0,1);assert(g.health==16&&!g.projectiles[0].life);
    game_reset(&g);g.room=8;g.x=24;g.y=24;g.invincible=255;
    run(&g,LEFT,45);assert(g.room==20&&(g.visited&(1UL<<20)));
    for(unsigned n=0;n<GAME_ENEMIES;n++)assert(g.enemies[n].kind==(n<4?33:39)&&g.enemies[n].hp==(n<4?10:6));
    picture(&g,"default/.build/native-western-clearing.ppm");
    memset(g.enemies,0,sizeof g.enemies);g.x=56;g.y=136;g.steps=0;
    run(&g,DOWN,80);assert(g.room==20&&g.y<160);
    g.x=112;g.y=152;g.steps=0;run(&g,DOWN,45);assert(g.room==21&&(g.visited&(1UL<<21)));
    for(unsigned n=0;n<4;n++)assert(g.enemies[n].kind==39&&g.enemies[n].hp==6);
    assert(!g.enemies[4].hp);picture(&g,"default/.build/native-southern-glade.ppm");
    memset(g.enemies,0,sizeof g.enemies);g.x=112;g.y=24;g.steps=0;run(&g,UP,45);assert(g.room==20);
    g.x=240;g.y=24;g.steps=0;run(&g,RIGHT,45);assert(g.room==8);
    game_set_defeated(&g,20,GAME_ENEMY_MASK);g.x=24;g.y=24;g.steps=0;run(&g,LEFT,45);assert(g.room==20);
    for(unsigned n=0;n<GAME_ENEMIES;n++)assert(!g.enemies[n].hp);
    game_render(&g);run(&g,MAP,1);game_render(&g);run(&g,0,1);run(&g,MAP,1);assert(!g.map_open);
    /* Complete the western loop through original room 128. */
    game_reset(&g);g.room=14;g.x=48;g.y=152;g.invincible=255;
    run(&g,DOWN,45);assert(g.room==22&&(g.visited&(1UL<<22)));
    for(unsigned n=0;n<5;n++)assert(g.enemies[n].kind==(n<4?33:36)&&g.enemies[n].hp==(n<4?10:4));
    picture(&g,"default/.build/native-western-junction.ppm");
    memset(g.enemies,0,sizeof g.enemies);g.x=32;g.y=152;g.steps=0;
    run(&g,DOWN,45);assert(g.room==20);
    memset(g.enemies,0,sizeof g.enemies);g.x=32;g.y=24;g.steps=0;
    run(&g,UP,45);assert(g.room==22);
    memset(g.enemies,0,sizeof g.enemies);g.x=48;g.y=24;g.steps=0;
    run(&g,UP,45);assert(g.room==14);
    {
        FILE *f=fopen("default/.build/fly_reference.bin","rb");assert(f);
        uint8_t header[8],v[16];assert(fread(header,1,8,f)==8&&!memcmp(header,"GAWFLY1",7));
        game_reset(&g);g.room=22;memset(g.enemies,0,sizeof g.enemies);
        g.enemies[4]=(Enemy){.x=128,.y=80,.kind=36,.hp=4};game_fly_init(&g,4);
        for(unsigned frame=0;frame<2048;frame++){
            assert(fread(v,1,16,f)==16);g.x=v[0];g.y=v[1];g.invincible=255;
            memset(g.projectiles,0,sizeof g.projectiles);run(&g,0,1);
            assert(g.fly.x==(uint16_t)(v[2]|v[3]<<8)&&g.fly.y==(uint16_t)(v[4]|v[5]<<8));
            assert(g.fly.vx==(int16_t)(v[6]|v[7]<<8)&&g.fly.vy==(int16_t)(v[8]|v[9]<<8));
            assert(g.fly.phase==v[10]&&g.fly.radius==v[11]);
            assert(g.enemies[4].x==v[12]&&g.enemies[4].y==v[13]&&g.enemies[4].direction==v[14]&&g.enemies[4].decision==v[15]);
            assert(g.projectiles[0].life==(frame%128?0:96));
            if(!(frame%128))assert(g.projectiles[0].kind==4);
        }
        assert(fgetc(f)==EOF);fclose(f);
        Fly before=g.fly;Enemy e=g.enemies[4];uint8_t animation=g.enemy_state[4];
        game_award(&g,LOOT_FREEZE);run(&g,0,10);
        assert(!memcmp(&g.fly,&before,sizeof before)&&g.enemies[4].decision==e.decision&&g.enemy_state[4]==animation);
        g.enemies[4].drop=0;game_damage_enemy(&g,4,0);assert(g.enemies[4].hp==2);
        run(&g,0,20);assert(!memcmp(&g.fly,&before,sizeof before)&&g.enemy_state[4]==animation);
        run(&g,0,1);assert(memcmp(&g.fly,&before,sizeof before));
        g.x=g.enemies[4].x;g.y=g.enemies[4].y;g.invincible=0;g.enemies[4].drop=255;
        memset(g.projectiles,0,sizeof g.projectiles);run(&g,0,1);assert(g.health==24);
        g.enemies[4].drop=g.enemies[4].stun=0;g.enemies[4].decision=100;
        g.fly=(Fly){(uint16_t)g.x<<8,(uint16_t)g.y<<8,0,0,0,0};
        run(&g,0,1);assert(g.health==18);
        f=fopen("default/.build/loot_reference.bin","rb");assert(f);int kind;
        while((kind=fgetc(f))!=EOF)for(unsigned random=0;random<256;random++){
            int loot=fgetc(f);assert(loot!=EOF&&game_loot(kind,random)==loot);
        }
        fclose(f);
    }
    game_reset(&g);g.room=21;g.x=240;g.y=24;g.invincible=255;
    run(&g,RIGHT,45);assert(g.room==23&&(g.visited&(1UL<<23)));
    for(unsigned n=0;n<5;n++)assert(g.enemies[n].kind==(n<2?39:32)&&g.enemies[n].hp==6);
    picture(&g,"default/.build/native-river-bend.ppm");
    g.enemies[0].hp=2;game_damage_enemy(&g,0,0);assert(game_defeated(&g,23)&1);
    memset(g.enemies,0,sizeof g.enemies);g.x=24;g.y=24;g.steps=0;
    run(&g,LEFT,45);assert(g.room==21);
    g.x=240;g.y=24;g.steps=0;run(&g,RIGHT,45);assert(g.room==23&&!g.enemies[0].hp);
    memset(g.enemies,0,sizeof g.enemies);g.x=184;g.y=24;g.steps=0;run(&g,UP,45);assert(g.room==8);
    memset(g.enemies,0,sizeof g.enemies);g.x=184;g.y=152;g.steps=0;run(&g,DOWN,45);assert(g.room==23);
    game_reset(&g);g.room=21;g.x=32;g.y=152;g.invincible=255;
    run(&g,DOWN,45);assert(g.room==24&&(g.visited&(1UL<<24)));
    for(unsigned n=0;n<3;n++)assert(g.enemies[n].kind==(n?39:51)&&g.enemies[n].hp==6);
    assert(!g.enemies[3].hp&&!g.enemies[4].hp);
    picture(&g,"default/.build/native-ocean-shore.ppm");
    memset(g.enemies+1,0,4*sizeof(Enemy));g.x=32;g.y=48;g.steps=0;
    {
        unsigned states=0,shot=0,sites=0;
        for(unsigned cell=16;cell<144;cell++)if(game_jump_site(24,cell))++sites;
        assert(sites);
        for(unsigned field=0;field<1800;field++){
            g.invincible=255;run(&g,0,1);states|=1u<<(g.enemy_state[0]&7);
            for(unsigned n=0;n<4;n++)if(g.projectiles[n].life&&g.projectiles[n].kind==4)shot=1;
        }
        assert(shot&&(states&(1u<<ENEMY_RISE))&&(states&(1u<<ENEMY_CHARGE))&&(states&(1u<<ENEMY_SINK)));
    }
    g.x=32;g.y=24;g.steps=0;run(&g,UP,45);assert(g.room==21);
    puts("PASS river bend/ocean shore, six transitions, packed retained kills, high visited bits and ocean jump/shot habitat");
    game_reset(&g);g.room=16;g.x=40;g.y=24;g.invincible=255;
    run(&g,UP,45);assert(g.room==GAME_STATUE_ROOM&&(g.visited&(1UL<<25)));
    for(unsigned n=0;n<4;n++)assert(g.enemies[n].kind==43&&g.enemies[n].hp==14);
    assert(!g.enemies[4].kind&&game_burn_count(g.room)==45);
    picture(&g,"default/.build/native-statue-forest.ppm");
    uint8_t fired=0;
    for(unsigned n=0;n<1024;n++){
        g.invincible=255;run(&g,0,1);
        for(unsigned j=0;j<4;j++)if(g.projectiles[j].life&&g.projectiles[j].kind==3)fired=1;
    }
    assert(fired);
    g.statues[0]=37;g.statues[1]=118;game_award(&g,LOOT_FREEZE);
    run(&g,0,254);assert(g.statues[0]==37&&g.statues[1]==118&&g.statue_freeze==1);
    run(&g,0,1);assert(g.statues[0]==37&&g.statues[1]==118&&!g.statue_freeze);
    run(&g,0,1);assert(g.statues[0]==36&&g.statues[1]==117);
    g.x=40;g.y=152;g.steps=g.attack=0;g.invincible=255;run(&g,DOWN,45);assert(g.room==16&&!g.statues[0]&&!g.statues[1]);
    game_reset(&g);g.room=25;g.x=240;g.y=56;g.invincible=255;
    run(&g,RIGHT,45);assert(g.room==26&&game_burn_count(g.room)==105);
    for(unsigned n=0;n<5;n++)assert(g.enemies[n].kind==(n<2?43:41)&&g.enemies[n].hp==(n<2?14:8));
    picture(&g,"default/.build/native-forest-clearing.ppm");
    int16_t mark_x=0,mark_y=0;
    for(unsigned cell=0;cell<160;cell++)if(game_burn_slot(26,(cell%16)*16+8,(cell/16)*16+16)==104){mark_x=(cell%16)*16+8;mark_y=(cell/16)*16+16;}
    assert(mark_x&&mark_y);memset(g.burned,0,sizeof g.burned);
    for(unsigned n=1;n<5;n++)g.enemies[n].drop=255;
    for(unsigned dir=0;dir<4&&!(g.burned[13]&1);dir++){
        g.enemies[0]=(Enemy){.x=mark_x,.y=mark_y,.kind=43,.hp=14,.direction=dir};g.enemy_state[0]=ENEMY_WALK;
        for(unsigned seed=0;seed<256;seed++)if((uint8_t)(seed*109+89)==224)g.random=seed;
        run(&g,0,1);
    }
    assert(g.burned[13]&1);
    g.x=240;g.y=56;g.steps=g.attack=0;g.invincible=255;run(&g,RIGHT,45);assert(g.room==27);
    for(unsigned n=0;n<5;n++)assert(g.enemies[n].kind==(n<2?58:41)&&g.enemies[n].hp==(n<2?2:8));
    picture(&g,"default/.build/native-eastern-forest.ppm");
    g.x=152;g.y=152;g.steps=g.attack=0;g.invincible=255;run(&g,DOWN,45);assert(g.room==11);
    g.x=24;g.y=64;g.steps=g.attack=0;g.invincible=255;run(&g,LEFT,45);assert(g.room==28);
    for(unsigned n=0;n<5;n++)assert(g.enemies[n].kind==(n<2?41:0));
    Enemy origin;assert(game_statue(28,0,&origin)&&origin.x==184&&origin.y==80);
    assert(game_statue(28,1,&origin)&&origin.x==88&&origin.y==80);
    picture(&g,"default/.build/native-temple-approach.ppm");
    g.statues[0]=37;g.statues[1]=119;game_award(&g,LOOT_FREEZE);run(&g,0,10);
    assert(g.statues[0]==37&&g.statues[1]==119&&g.statue_freeze==245);
    g.x=240;g.y=64;g.steps=g.attack=0;g.invincible=255;run(&g,RIGHT,45);assert(g.room==11);
    g.x=152;g.y=24;g.steps=g.attack=0;g.invincible=255;run(&g,UP,45);assert(g.room==27);
    g.x=24;g.y=56;g.steps=g.attack=0;g.invincible=255;run(&g,LEFT,45);assert(g.room==26);
    g.x=24;g.y=56;g.steps=g.attack=0;g.invincible=255;run(&g,LEFT,45);assert(g.room==25);
    puts("PASS connected forest clearing/eastern forest/temple approach, eight transitions, complete encounters, 105th ground mark and temple clock");
    puts("PASS statue forest entry/return, all four source floor changers, aimed hazards and 255-field clock pause");
    /* All original spawns survive extraction, including actors beyond slot 4. */
    {
        Enemy e;
        for(unsigned room=0;room<GAME_ROOM_COUNT;room++)for(unsigned n=0;n<GAME_ENEMIES;n++){
            game_spawn(room,n,&e);
            if(n>=5)assert(e.kind==((room==20||((room==8||room==38)&&n==5))?39:room==16&&n==5?41:0));
        }
        game_reset(&g);g.room=15;g.x=240;g.y=96;g.invincible=255;
        run(&g,RIGHT,45);assert(g.room==16);
        for(unsigned n=0;n<6;n++)assert(g.enemies[n].kind==(n<3?43:41));
        g.enemies[5].hp=2;game_damage_enemy(&g,5,0);assert(game_defeated(&g,16)==32);
        uint8_t data[GAME_SAVE_BYTES];Game restored;
        game_save_pack(&g,data);assert(game_save_unpack(&restored,data));
        assert(game_defeated(&restored,16)==32&&!game_defeated(&restored,15)&&!game_defeated(&restored,17));
        /* A real swing must reach the seventh actor, with the normal reward. */
        game_reset(&g);g.direction=0;g.random=131;
        uint8_t background[32*32];game_render(&g);
        for(unsigned y=0;y<32;y++)for(unsigned x=0;x<32;x++)background[y*32+x]=game_video_pixel(120+x,72+y);
        g.enemies[6]=(Enemy){136,96,38,2,0,0,0,255};game_render(&g);
        unsigned changed=0;
        for(unsigned y=0;y<32;y++)for(unsigned x=0;x<32;x++)changed+=background[y*32+x]!=game_video_pixel(120+x,72+y);
        assert(changed); /* The highest actor slot contributes actual sprite pixels. */
        run(&g,ATTACK,1);run(&g,0,5);
        assert(!g.enemies[6].hp&&(game_defeated(&g,3)&64));
        game_award(&g,LOOT_FREEZE);
        /* Splitting can use the last slot but cannot overwrite a full pool. */
        game_reset(&g);
        for(unsigned n=0;n<6;n++)g.enemies[n]=(Enemy){80,80,39,6,0,0,0,0};
        g.can_split=1;game_damage_enemy(&g,0,0);
        assert(g.enemies[6].kind==39&&g.enemies[6].hp==6&&(g.hit_mask&64));
        Enemy last=g.enemies[6];g.can_split=2;game_damage_enemy(&g,1,0);
        assert(!memcmp(&last,&g.enemies[6],sizeof last));
        game_award(&g,LOOT_FREEZE);for(unsigned n=0;n<GAME_ENEMIES;n++)assert(g.enemies[n].drop==255);
        puts("PASS complete six/seven-actor encounters, high-slot axe damage, clock, bounded splitting and saved kill flags");
    }
    /* Three new branches, including the top visited bit and last packed
     * encounter byte. Returning must retain only the killed spawn. */
    game_reset(&g);g.room=11;g.x=240;g.y=56;g.invincible=255;
    run(&g,RIGHT,45);assert(g.room==29&&(g.visited&(1UL<<29)));
    for(unsigned n=0;n<5;n++)assert(g.enemies[n].kind==(n<4?41:42)&&g.enemies[n].hp==(n<4?8:12));
    picture(&g,"default/.build/native-snake-grove.ppm");
    g.enemies[4].hp=2;game_damage_enemy(&g,4,0);assert(game_defeated(&g,29)==16);
    memset(g.enemies,0,sizeof g.enemies);g.x=24;g.y=56;g.steps=g.attack=0;run(&g,LEFT,45);assert(g.room==11);
    memset(g.enemies,0,sizeof g.enemies);g.x=240;g.y=56;g.steps=g.attack=0;run(&g,RIGHT,45);
    assert(g.room==29&&!g.enemies[4].hp&&g.enemies[0].hp==8);
    game_reset(&g);g.room=2;g.x=112;g.y=152;g.invincible=255;
    run(&g,DOWN,45);assert(g.room==30&&(g.visited&(1UL<<30)));
    for(unsigned n=0;n<5;n++)assert(g.enemies[n].kind==(n<4?38:32)&&g.enemies[n].hp==(n<4?2:6));
    picture(&g,"default/.build/native-southern-field.ppm");
    memset(g.enemies,0,sizeof g.enemies);g.x=112;g.y=24;g.steps=g.attack=0;run(&g,UP,45);assert(g.room==2);
    game_reset(&g);g.room=24;g.x=240;g.y=40;g.invincible=255;
    run(&g,RIGHT,45);assert(g.room==31&&(g.visited&(1UL<<31)));
    for(unsigned n=0;n<4;n++)assert(g.enemies[n].kind==(n<3?38:39)&&g.enemies[n].hp==(n<3?2:6));
    picture(&g,"default/.build/native-eastern-shore.ppm");
    g.enemies[3].hp=2;game_damage_enemy(&g,3,0);assert(game_defeated(&g,31)==8&&!game_defeated(&g,30));
    {
        Game restored;uint8_t data[GAME_SAVE_BYTES];
        g.visited=GAME_VISITED_MASK;g.quests=0xffff;g.keys=g.coins=255;
        game_set_defeated(&g,29,16);game_set_defeated(&g,30,31);
        game_save_pack(&g,data);assert(game_save_unpack(&restored,data));
        assert(restored.visited==GAME_VISITED_MASK&&restored.quests==0xffff&&restored.keys==255&&restored.coins==255);
        assert(game_defeated(&restored,29)==16&&game_defeated(&restored,30)==31&&game_defeated(&restored,31)==8);
        /* Exhaust all checksum values for the two unused flag boundaries.
         * This proves reserved bits reject even when their CRC is correct,
         * without duplicating the production checksum implementation. */
        for(unsigned bit=161;bit<=162;bit++){
            game_save_pack(&g,data);assert(game_save_valid(data));
            data[GAME_SAVE_FLAGS_AT+(bit>>3)]|=1<<(bit&7);
            for(unsigned crc=0;crc<65536UL;crc++){
                data[GAME_SAVE_CRC_AT]=crc;data[GAME_SAVE_CRC_AT+1]=crc>>8;assert(!game_save_valid(data));
            }
        }
    }
    memset(g.enemies,0,sizeof g.enemies);g.x=24;g.y=40;g.steps=g.attack=0;run(&g,LEFT,45);assert(g.room==24);
    memset(g.enemies,0,sizeof g.enemies);g.x=240;g.y=40;g.steps=g.attack=0;run(&g,RIGHT,45);
    assert(g.room==31&&!g.enemies[3].hp&&g.enemies[0].hp==2);
    g.map_open=1;picture(&g,"default/.build/native-all-32-map.ppm");
    game_reset(&g);g.room=17;g.x=80;g.y=24;g.invincible=255;memset(g.enemies,0,sizeof g.enemies);
    run(&g,UP,45);assert(g.room==32&&(g.visited&GAME_VISIT(32)));
    for(unsigned i=0;i<4;i++)assert(g.enemies[i].kind==(i==3?35:33)&&g.enemies[i].hp==(i==3?2:10));
    picture(&g,"default/.build/native-rocky-pass.ppm");
    game_damage_enemy(&g,3,0);assert(!g.enemies[3].hp&&(game_defeated(&g,32)&8));
    g.x=80;g.y=152;g.steps=0;run(&g,DOWN,45);assert(g.room==17);
    g.x=80;g.y=24;g.steps=0;run(&g,UP,45);assert(g.room==32&&!g.enemies[3].hp);
    {
        FILE *f=fopen("default/.build/moth_reference.bin","rb");assert(f);
        uint8_t v[16],head[8];assert(fread(head,1,8,f)==8&&!memcmp(head,"GAWFLY1",7));
        game_reset(&g);g.room=32;memset(g.enemies,0,sizeof g.enemies);
        g.enemies[3]=(Enemy){.x=128,.y=80,.kind=35,.hp=2};game_fly_init(&g,3);
        for(unsigned frame=0;frame<2048;frame++){
            assert(fread(v,1,16,f)==16);g.x=v[0];g.y=v[1];g.invincible=255;run(&g,0,1);
            assert(g.fly.x==(uint16_t)(v[2]|v[3]<<8)&&g.fly.y==(uint16_t)(v[4]|v[5]<<8));
            assert(g.fly.vx==(int16_t)(v[6]|v[7]<<8)&&g.fly.vy==(int16_t)(v[8]|v[9]<<8));
            assert(g.fly.phase==v[10]&&g.fly.radius==v[11]);
            assert(g.enemies[3].x==v[12]&&g.enemies[3].y==v[13]&&g.enemies[3].direction==v[14]&&!g.enemies[3].decision);
            for(unsigned shot=0;shot<4;shot++)assert(!g.projectiles[shot].life);
        }
        assert(fgetc(f)==EOF);fclose(f);
        Fly before=g.fly;game_award(&g,LOOT_FREEZE);run(&g,0,10);assert(!memcmp(&g.fly,&before,sizeof before));
        g.x=136;g.y=112;g.invincible=0;g.enemies[3].drop=0;g.enemies[3].x=g.x;g.enemies[3].y=g.y;
        g.fly=(Fly){(uint16_t)g.x<<8,(uint16_t)g.y<<8,0,0,0,0};run(&g,0,1);assert(g.health==22);
        game_damage_enemy(&g,3,0);assert(!g.enemies[3].hp);
        g.visited=GAME_VISITED_MASK;uint8_t data[GAME_SAVE_BYTES];game_save_pack(&g,data);
        Game restored;assert(game_save_unpack(&restored,data)&&restored.visited==GAME_VISITED_MASK&&(game_defeated(&restored,32)&8));
        assert(GAME_VISIT(6)==GAME_VISIT(2)&&GAME_VISIT(7)==GAME_VISIT(2));
        assert(GAME_VISIT(33)==(1UL<<7)&&GAME_VISIT(34)==(UINT64_C(1)<<32)&&GAME_VISIT(38)==(UINT64_C(1)<<35)&&GAME_VISIT(39)==(UINT64_C(1)<<36)&&GAME_VISITED_MASK==UINT64_C(0x7fffffffff));
    }
    game_reset(&g);g.room=32;g.x=112;g.y=24;g.invincible=255;memset(g.enemies,0,sizeof g.enemies);
    run(&g,UP,45);assert(g.room==33&&(g.visited&GAME_VISIT(33)));
    for(unsigned i=0;i<4;i++)assert(g.enemies[i].kind==(i<2?44:41)&&g.enemies[i].hp==(i<2?6:8));
    picture(&g,"default/.build/native-northern-grove.ppm");
    g.enemies[3].hp=2;game_damage_enemy(&g,3,0);assert(game_defeated(&g,33)==8);
    g.x=112;g.y=152;g.steps=0;run(&g,DOWN,45);assert(g.room==32);
    g.x=112;g.y=24;g.steps=0;run(&g,UP,45);assert(g.room==33&&!g.enemies[3].hp);
    {
        uint8_t data[GAME_SAVE_BYTES];Game restored;g.visited=UINT32_MAX;game_save_pack(&g,data);
        assert(game_save_unpack(&restored,data)&&game_defeated(&restored,33)==8&&restored.visited==UINT32_MAX);
        FILE *f=fopen("default/.build/skeleton_reference.bin","rb");assert(f);uint8_t v[4];unsigned count=0;
        while(fread(v,1,4,f)==4){
            game_reset(&g);g.room=1;g.x=200;g.y=144;memset(g.enemies,0,sizeof g.enemies);
            g.enemies[0]=(Enemy){136,112,44,6,v[0],0,0,0};g.enemy_state[0]=ENEMY_WALK;
            for(unsigned seed=0;seed<256;seed++)if(((seed*109+89)&15)==v[1]){g.random=seed;break;}
            run(&g,0,1);assert(g.enemy_state[0]==v[2]&&g.enemies[0].decision==v[3]);
            for(unsigned shot=0;shot<4;shot++)assert(!g.projectiles[shot].life);
            ++count;
        }
        assert(count==64&&feof(f));fclose(f);
    }
    for(unsigned d=0;d<4;d++){
        game_reset(&g);g.room=1;g.x=200;g.y=144;memset(g.enemies,0,sizeof g.enemies);
        g.enemies[0]=(Enemy){136,112,44,6,d,0,8,0};g.enemy_state[0]=ENEMY_WALK;
        run(&g,0,8);assert(g.enemies[0].x==136+(d==2?-8:d==3?8:0)&&g.enemies[0].y==112+(d==0?-8:d==1?8:0));
    }
    for(unsigned rest=0;rest<2;rest++){
        game_reset(&g);g.room=1;g.direction=0;g.attack=16;memset(g.enemies,0,sizeof g.enemies);
        g.enemies[0]=(Enemy){136,88,44,6,0,0,64,255};g.enemy_state[0]=rest?ENEMY_RECOVER:ENEMY_WALK;
        run(&g,0,1);assert(g.enemies[0].hp==(rest?4:6));
    }
    game_reset(&g);g.room=1;g.x=200;g.y=144;memset(g.enemies,0,sizeof g.enemies);
    g.enemies[0]=(Enemy){136,112,44,6,0,0,64,0};g.enemy_state[0]=ENEMY_RECOVER;
    game_award(&g,LOOT_FREEZE);run(&g,0,10);assert(g.enemies[0].decision==64);
    g.enemies[0].drop=0;run(&g,0,63);assert(g.enemies[0].decision==1&&g.enemy_state[0]==ENEMY_RECOVER);
    run(&g,0,1);assert(g.enemy_state[0]==ENEMY_CHOOSE);
    g.x=136;g.y=112;g.invincible=0;g.enemies[0].drop=255;run(&g,0,1);assert(g.health==20);
    /* Defeat effects reserve their slot even if the source selects no loot.
     * Their reward stays uncollectible until the four-pose effect finishes. */
    game_reset(&g);memset(g.enemies,0,sizeof g.enemies);g.x=40;g.y=144;g.random=195;
    g.enemies[0]=(Enemy){128,112,32,2,0,0,0,0};game_damage_enemy(&g,0,0);
    assert(g.enemy_state[0]==ENEMY_DYING&&g.enemies[0].decision==16&&g.enemies[0].drop==LOOT_HORNS);
    assert(!game_collect(&g,0)&&!g.coins&&(game_defeated(&g,3)&1));
    g.paused=1;run(&g,0,7);assert(g.enemies[0].decision==16);g.paused=0;
    game_award(&g,LOOT_FREEZE);assert(g.enemies[0].drop==LOOT_HORNS);
    g.x=128;g.y=112;
    for(unsigned frame=0;frame<GAME_DEATH_FRAMES;frame++){
        assert(g.enemy_state[0]==ENEMY_DYING&&!game_collect(&g,0));
        if(!(frame&3)){
            char name[80];snprintf(name,sizeof name,"default/.build/native-defeat-%u.ppm",frame/4);picture(&g,name);
        }
        run(&g,0,1);
        assert(g.health==24&&!g.coins);
    }
    assert(g.enemy_state[0]!=ENEMY_DYING&&g.enemies[0].stun==1&&g.enemies[0].decision==104);
    assert(game_collect(&g,0)==LOOT_HORNS&&g.coins==5&&!game_collect(&g,0));
    game_reset(&g);g.x=40;g.y=144;
    for(unsigned i=0;i<GAME_ENEMIES;i++)g.enemies[i]=(Enemy){128,112,32,6,0,0,0,0};
    g.enemies[0].kind=39;g.can_split=1;g.enemies[1].hp=0;g.enemies[1].drop=0;
    g.enemies[1].decision=16;g.enemy_state[1]=ENEMY_DYING;
    game_damage_enemy(&g,0,0);assert(g.enemies[0].hp==4&&!g.enemies[1].hp&&g.enemy_state[1]==ENEMY_DYING);
    run(&g,0,16);assert(g.enemy_state[1]!=ENEMY_DYING&&!g.enemies[1].drop);
    for(unsigned k=0;k<10;k++){
        static const uint8_t kinds[]={32,33,35,36,38,39,41,42,43,44};
        game_reset(&g);memset(g.enemies,0,sizeof g.enemies);g.x=128;g.y=136;g.direction=0;
        g.enemies[0]=(Enemy){128,112,kinds[k],2,0,0,0,0};game_enemy_start(&g,0);
        for(unsigned age=0;age<48;age++){
            assert(g.enemy_state[0]==ENEMY_APPEAR&&g.enemies[0].decision==48-age);
            if(age<12)g.attack=16;else {g.attack=0;g.y=112;}
            if(!k&&!(age&15)){
                char name[80];snprintf(name,sizeof name,"default/.build/native-appear-%u.ppm",age/16);picture(&g,name);
            }
            run(&g,0,1);
            assert(g.enemies[0].hp==2&&g.enemies[0].x==128&&g.enemies[0].y==112&&g.health==24);
            for(unsigned shot=0;shot<4;shot++)assert(!g.projectiles[shot].life);
        }
        assert(g.enemy_state[0]==ENEMY_CHOOSE&&!g.enemies[0].decision);
        if(GAME_FLY(kinds[k]))assert(!g.fly.radius);
    }
    game_reset(&g);memset(g.enemies,0,sizeof g.enemies);g.x=40;g.y=144;
    g.enemies[0]=(Enemy){128,112,32,6,0,0,0,0};game_enemy_start(&g,0);
    g.paused=1;run(&g,0,10);assert(g.enemies[0].decision==48);g.paused=0;
    game_award(&g,LOOT_FREEZE);run(&g,0,10);assert(g.enemies[0].decision==48&&g.enemies[0].drop==245);
    g.enemies[0].drop=0;run(&g,0,47);assert(g.enemies[0].decision==1);
    run(&g,0,1);assert(g.enemy_state[0]==ENEMY_CHOOSE);
    for(unsigned k=0;k<3;k++){
        static const uint8_t kinds[]={46,51,58};
        g.enemies[0]=(Enemy){128,112,kinds[k],6,0,0,0,0};game_enemy_start(&g,0);
        assert(g.enemy_state[0]==(k==2?ENEMY_LEAF_START:ENEMY_HIDDEN));
    }
    for(unsigned k=0;k<2;k++){
        g.enemies[0]=(Enemy){128,112,k?36:32,6,0,0,0,0};game_enemy_start(&g,0);
        game_damage_enemy(&g,0,0);assert(g.enemies[0].hp==4&&g.enemy_state[0]!=ENEMY_APPEAR);
    }
    game_reset(&g);memset(g.enemies,0,sizeof g.enemies);g.x=40;g.y=144;
    g.enemies[0]=(Enemy){128,112,58,2,0,0,0,0};game_enemy_start(&g,0);
    g.paused=1;run(&g,0,5);assert(g.enemies[0].decision==32);g.paused=0;
    g.enemies[0].drop=10;run(&g,0,10);assert(g.enemies[0].decision==32&&!g.enemies[0].drop);
    for(unsigned age=0;age<32;age++){
        assert(g.enemy_state[0]==ENEMY_LEAF_START&&g.enemies[0].decision==32-age);
        run(&g,0,1);assert(g.enemies[0].x==128&&g.enemies[0].y==112);
    }
    assert(g.enemy_state[0]==ENEMY_CHOOSE);
    game_enemy_start(&g,0);g.x=128;g.y=112;g.invincible=0;
    run(&g,0,32);assert(g.health==24&&g.enemy_state[0]==ENEMY_CHOOSE);
    run(&g,0,1);assert(g.health==18);
    game_enemy_start(&g,0);g.x=128;g.y=136;g.direction=0;g.attack=16;g.hit_mask=0;
    run(&g,0,1);assert(!g.enemies[0].hp&&g.enemy_state[0]==ENEMY_DYING);
    puts("PASS leaf startup: 32 stationary fields, pause/freeze, delayed body damage and local axe vulnerability");
    puts("PASS protected appearance: ten kinds, 48 fields, three poses, no contact/axe/shots/motion, paused/frozen timing, aquatic/leaf exceptions and trusted late-phase hits");
    puts("PASS defeat burst: four poses, delayed collection, fresh pickup lifetime, pause/clock behavior, empty reward and reserved split slot");
    puts("PASS northern grove: actual travel/return, all 64 source skeleton choices, movement, rest-only axe vulnerability, contact, freeze, retained kill and final checkpoint bit");
    puts("PASS rocky pass: complete original encounter, two real routes, type-35 flight/no firing/contact/freeze/kill, reclaimed map bit and checkpoint");
    puts("PASS snake grove/village field/eastern shore: six transitions, full encounters, retained kills, all current exploration facts and tag-21 two-block checkpoint");
    puts("PASS western loop, flying enemy vs 2048 original motion/firing fields, freeze/hurt continuity, body damage and all 3328 source loot outcomes");
    puts("PASS western clearing travel, strong encounter, border collision, cleared-room revisit and packed checkpoint fields");
    puts("PASS sea coast, four original jump trajectories, peak shot, negative Y, phase immunity, freeze/hurt pause and shieldable aimed shot");
    puts("PASS floor-changing monster, rare personal keys, pause/recovery, transient terrain and room 16");
    puts("PASS western lanes/graveyard travel, biome tile windows, overlays and title return");
    puts("PASS accessible eastern/western routes, leaf charging and earned clock loot");
    puts("PASS forest, snake motion/shot/shield behavior and freeze-clock combat");
    puts("PASS source loot probabilities, distinct rewards, MP, expiry and the new northern clearing");
    puts("PASS Solo/UzeNet title choices, Continue gating, held confirmation and two new outdoor routes");
    puts("PASS shop prices/limits, inventory pause, feather cancel/use, horn saturation, rest replenishment");
    game_reset(&g);g.room=30;g.x=112;g.y=152;g.invincible=255;
    memset(g.enemies,0,sizeof g.enemies);run(&g,DOWN,45);
    assert(g.room==34&&(g.visited&GAME_VISIT(34)));
    assert(g.enemies[0].kind==38&&g.enemies[1].kind==38&&g.enemies[2].kind==38&&g.enemies[3].kind==32);
    game_set_defeated(&g,34,8);
    {
        Game restored;uint8_t data[GAME_SAVE_BYTES];game_save_pack(&g,data);
        assert(game_save_unpack(&restored,data)&&(restored.visited&GAME_VISIT(34))&&game_defeated(&restored,34)==8);
    }
    memset(g.enemies,0,sizeof g.enemies);g.x=112;g.y=24;g.steps=0;
    run(&g,UP,45);assert(g.room==30);
    puts("PASS southern meadow source encounter, south/north gates, exploration above bit31 and expanded checkpoint");
    game_reset(&g);g.room=33;g.x=112;g.y=24;g.invincible=255;
    memset(g.enemies,0,sizeof g.enemies);run(&g,UP,45);
    assert(g.room==35&&(g.visited&GAME_VISIT(35)));
    for(unsigned i=0;i<GAME_ENEMIES;i++)assert(!g.enemies[i].kind);
    picture(&g,"default/.build/native-mountain-foot.ppm");
    memset(g.enemies,0,sizeof g.enemies);g.x=112;g.y=152;g.steps=0;
    run(&g,DOWN,45);assert(g.room==33);
    game_reset(&g);g.room=34;g.x=240;g.y=56;g.invincible=255;
    memset(g.enemies,0,sizeof g.enemies);run(&g,RIGHT,45);
    assert(g.room==36&&(g.visited&GAME_VISIT(36)));
    for(unsigned i=0;i<5;i++)assert(g.enemies[i].kind==(i<2?38:32));
    picture(&g,"default/.build/native-southern-road.ppm");
    game_set_defeated(&g,36,16);
    {Game restored;uint8_t data[GAME_SAVE_BYTES];game_save_pack(&g,data);
     assert(game_save_unpack(&restored,data)&&game_defeated(&restored,36)==16&&(restored.visited&GAME_VISIT(36)));}
    memset(g.enemies,0,sizeof g.enemies);g.x=24;g.y=56;g.steps=0;
    run(&g,LEFT,45);assert(g.room==34);
    puts("PASS mountain foot/southern road, four gates, five original actors, bits 33/34 and runtime defeat bit 256 across bytes");
    game_reset(&g);g.room=35;g.x=112;g.y=152;g.invincible=255;
    run(&g,UP,60);assert(g.room==GAME_NORTH_HOUSE);
    assert(GAME_VISIT(GAME_NORTH_HOUSE)==GAME_VISIT(35));
    for(unsigned i=0;i<GAME_ENEMIES;i++)assert(!g.enemies[i].kind);
    picture(&g,"default/.build/native-north-house.ppm");
    assert(game_neighbor(GAME_NORTH_HOUSE,0)==255&&game_neighbor(GAME_NORTH_HOUSE,1)==255);
    g.x=216;g.y=72;g.steps=g.attack=0;g.direction=0;g.previous=0;g.health=5;g.mana=2;g.coins=19;
    run(&g,ATTACK,1);assert(g.dialog==TALK_PAID_INN);run(&g,0,1);run(&g,ATTACK,1);
    assert(g.dialog==TALK_INN_POOR&&g.health==5&&g.coins==19&&g.mana==2);
    g.dialog=g.previous=0;g.coins=20;run(&g,ATTACK,1);run(&g,0,1);run(&g,ATTACK,1);
    assert(g.health==24&&g.coins==0&&g.mana==2&&g.dialog==TALK_RESTED);
    g.dialog=g.previous=0;g.x=152;g.health=5;g.coins=200;
    run(&g,ATTACK,1);assert(g.dialog==TALK_SHOP);run(&g,0,1);run(&g,ATTACK,1);
    assert(g.apple&&g.coins==100);run(&g,0,1);run(&g,ATTACK,1);run(&g,0,1);run(&g,ATTACK,1);
    assert(g.dialog==TALK_FULL&&g.coins==100);
    g.dialog=g.previous=0;run(&g,ITEMS,1);run(&g,UP,1);assert(g.menu==3);
    run(&g,ATTACK,1);assert(g.dialog==TALK_APPLE);run(&g,0,1);run(&g,ATTACK,1);
    assert(g.health==24&&!g.apple&&g.mana==2);
    g.apple=1;g.previous=0;run(&g,ITEMS,1);run(&g,UP,1);run(&g,ATTACK,1);
    assert(g.dialog==TALK_FULL_LIFE&&g.apple);
    g.dialog=g.previous=0;g.x=184;g.y=72;g.steps=0;g.health=19;
    run(&g,ATTACK,1);assert(g.dialog==TALK_SAVE);run(&g,0,1);run(&g,ATTACK,1);assert(g.save_requested);
    {Game restored;uint8_t data[GAME_SAVE_BYTES];game_save_pack(&g,data);
     assert(game_save_unpack(&restored,data)&&restored.room==35&&restored.x==104&&restored.y==80&&restored.checkpoint==2&&restored.apple);
     restored.room=36;restored.feather=1;restored.dialog=TALK_FEATHER;restored.previous=0;
     run(&restored,ATTACK,1);assert(restored.room==35&&restored.x==104&&restored.y==80&&!restored.feather);}
    g.dialog=g.save_requested=g.previous=g.steps=0;g.x=136;g.y=152;
    run(&g,DOWN,5);assert(g.room==35&&g.x==104&&g.y==80);
    for(unsigned target=38;target<=39;target++){
        uint8_t direction=target==38?RIGHT:DOWN;
        game_reset(&g);g.room=36;g.x=target==38?240:112;g.y=target==38?56:152;g.invincible=255;
        memset(g.enemies,0,sizeof g.enemies);run(&g,direction,45);
        assert(g.room==target&&game_visited(&g,target));
        for(unsigned i=0;i<GAME_ENEMIES;i++){
            uint8_t kind=target==38?(i<3?32:i<5?38:i==5?39:0):(i<2?38:i==2?39:0);
            assert(g.enemies[i].kind==kind);
        }
        picture(&g,target==38?"default/.build/native-southern-crossroads.ppm":"default/.build/native-southern-lowlands.ppm");
        uint8_t mask=target==38?32:4;game_set_defeated(&g,target,mask);
        {Game restored;uint8_t data[GAME_SAVE_BYTES];game_save_pack(&g,data);
         assert(game_save_unpack(&restored,data)&&game_defeated(&restored,target)==mask&&game_visited(&restored,target));}
        memset(g.enemies,0,sizeof g.enemies);g.x=target==38?24:112;g.y=target==38?56:24;g.steps=0;
        run(&g,target==38?LEFT:UP,45);assert(g.room==36);
        memset(g.enemies,0,sizeof g.enemies);g.x=target==38?240:112;g.y=target==38?56:152;g.steps=0;
        run(&g,direction,45);assert(g.room==target&&!g.enemies[target==38?5:2].kind);
    }
    for(unsigned target=40;target<=41;target++){
        uint8_t horizontal=target==41;
        game_reset(&g);g.room=38;g.x=horizontal?240:112;g.y=horizontal?56:152;g.invincible=255;
        memset(g.enemies,0,sizeof g.enemies);run(&g,horizontal?RIGHT:DOWN,45);
        assert(g.room==target&&game_visited(&g,target));
        for(unsigned i=0;i<GAME_ENEMIES;i++){
            uint8_t kind=i<(horizontal?1:2)?32:i<(horizontal?4:5)?38:0;
            assert(g.enemies[i].kind==kind);
        }
        picture(&g,horizontal?"default/.build/native-eastern-road.ppm":"default/.build/native-southern-copse.ppm");
        uint8_t mask=horizontal?8:16;game_set_defeated(&g,target,mask);
        {Game restored;uint8_t data[GAME_SAVE_BYTES];game_save_pack(&g,data);
         assert(game_save_unpack(&restored,data)&&game_defeated(&restored,target)==mask&&game_visited(&restored,target));}
        memset(g.enemies,0,sizeof g.enemies);g.x=horizontal?24:112;g.y=horizontal?56:24;g.steps=0;
        run(&g,horizontal?LEFT:UP,45);assert(g.room==38);
        memset(g.enemies,0,sizeof g.enemies);g.x=horizontal?240:112;g.y=horizontal?56:152;g.steps=0;
        run(&g,horizontal?RIGHT:DOWN,45);assert(g.room==target&&!g.enemies[horizontal?3:4].kind);
    }
    g.visited=GAME_VISITED_MASK;g.map_open=1;picture(&g,"default/.build/native-forty-two-room-map.ppm");g.map_open=0;
    puts("PASS southern copse/eastern road: four source gates, nine actors, retained kills, bits 37/38 and final checkpoint flag 160");
    puts("PASS southern crossroads/lowlands: four gates, nine source actors, retained kills, bits 35/36 and final checkpoint flags");
    puts("PASS northern house: reachable on foot, paid inn, apple shop/use/full-life retention, saved stock/location and feather destination");
    puts("PASS village doors, six NPCs, dialogue pause, free inn, checkpoint, corrupt saves, confirmed new game");
    puts("PASS directional shield, attack/strong-shot vulnerability, knockback, invulnerability, edge safety");
    puts("PASS north/south world graph, visited map, map pause, split enemy, strong projectile");
    puts("PASS enemy movement rates, shot windup/speed/damage, pause, walls, room cleanup, bounded pool");
    puts("PASS native room traversal, walls, pause, axe damage, drops, invulnerability, restart, compositor");
    return 0;
}
