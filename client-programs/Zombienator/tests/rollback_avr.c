/* Actual AVR simulation + actual SPI driver. Result is inspected by debugger. */
#include "Zombienator.h"
#include "zsnapshot.h"
#include "zinput.h"
#include "znetwork.h"
#include <spiram.h>
#include <util/atomic.h>
#include <util/crc16.h>
#undef sprites
volatile uint8_t test_phase,test_error;
volatile uint16_t test_tiles,test_steps;
volatile uint32_t test_hash;
volatile uint8_t test_cache_checks;
volatile uint8_t test_camera_checks;
volatile uint8_t test_population_checks;
volatile uint16_t test_stack_gap;
extern uint8_t __bss_end;

void InputDeviceHandler(void);
extern volatile uint16_t joypad1_status_lo,joypad2_status_lo;
__attribute__((noinline)) void test_done(void){asm volatile("" ::: "memory");}
static uint8_t check_cache(void){
    static const int8_t moves[][2] PROGMEM={
        {0,0},{1,0},{0,1},{-1,0},{0,-1},{1,1},{-1,-1},{1,-1},{-1,1},
        {3,2},{-3,-2},{0,0}
    };
    for(uint8_t players=1;players<=2;players++){
        ZBegin(players,1);world.mains.x.p=6;world.mains.y.p=12;
        for(uint8_t n=0;n<sizeof moves/sizeof moves[0];n++){
            world.mains.x.p+=(int8_t)pgm_read_byte(&moves[n][0]);
            world.mains.y.p+=(int8_t)pgm_read_byte(&moves[n][1]);
            /* Create/move/remove a pickup; then leave a stationary cache. */
            PowerStruct *p=&world.game.powerups[0];
            p->type=n%3?0:1;p->tile=66;p->megax=world.mains.x.p;
            p->megay=world.mains.y.p;p->x=2;p->y=2;
            uint32_t before=ZHash();ZPresent();
            if(ZHash()!=before)return 22;
            for(uint8_t y=players;y<32+players;y++)for(uint8_t x=0;x<32;x++){
                uint8_t expected=p->type&&x==2&&y==2+players?66:ZMapTile(&world.mains,x,y);
                if(vram[(uint16_t)y*32+x]!=expected)return 23;
            }
            test_cache_checks++;
        }
    }
    return 0;
}
static uint32_t packet(uint8_t kind,uint16_t x,uint16_t y,uint8_t flags){
    return (uint32_t)x|((uint32_t)(y/2)<<10)|((uint32_t)kind<<20)|((uint32_t)flags<<24);
}
static uint8_t check_cameras(void){
    z_online=1;znet.players=4;znet.active=15;znet.host=0;znet.seat=2;ZBegin(2,123);ZAuthorityBegin();
    uint16_t y;
    for(y=32;y<900;y+=8){
        uint8_t clear=1;
        for(uint16_t x=250;x<=320;x++)if(mapcollide(&world.mains,x+5,y+13))clear=0;
        if(clear)break;
    }
    if(y>=900)return 24;
    world.local.x=250;world.local.y=y;world.local.flags=PLAYERHURT;
    RemotePlayer *p=&world.authority.peers[0];p->x=p->tx=650;p->y=p->ty=y;p->flags=3;
    for(uint8_t i=0;i<60;i++)ZOnlineStep(BTN_RIGHT);
    if(world.local.x!=310||p->x!=650||world.mains.x.p||world.mains.x.s)return 25;
    world.local.flags=0;
    uint32_t before=ZHash();ZPresent();if(ZHash()!=before)return 26;
    uint16_t camera=z_camera_x;
    if(sprites[6].x!=Z_HIDDEN_SPRITE)return 27;
    p->x=320;ZPresent();if(z_camera_x!=camera||sprites[6].x==Z_HIDDEN_SPRITE)return 28;
    p->x=650;ZPresent();if(z_camera_x!=camera)return 29;
    test_camera_checks=1;return 0;
}
static uint8_t check_population(void){
    z_online=1;znet.players=4;znet.active=15;znet.host=0;znet.seat=2;ZBegin(2,1234567);ZAuthorityBegin();world.authority.dirty=0;
    for(uint8_t i=0;i<32;i++)ritual(world.zombies,&world.game,&world.mains);
    if(world.game.zombies!=8)return 40;
    for(uint8_t i=0;i<8;i++)if(world.zombies[i].kill==3||world.authority.generation[i]!=1||world.authority.cooldown[i]!=60)return 41;
    world.zombies[0].kill=3;ritual(world.zombies,&world.game,&world.mains);
    if(world.zombies[0].kill!=3)return 42;
    for(uint8_t i=0;i<60;i++)ZAuthorityTick();
    world.authority.dirty=0;
    ritual(world.zombies,&world.game,&world.mains);
    if(world.zombies[0].kill==3||world.authority.generation[0]!=2)return 43;
    world.local.life=0;ZRespawnLocal();
    if(world.local.life!=3||world.authority.generation[0]!=2)return 44;
    /* Either shooter can score, but a repeated state cannot revive a local kill. */
    if(!ZAuthorityReceive(0,packet(7,200,200,12|(2<<5))))return 45;
    ItemStruct shot={0};shot.x=shot.y=200;
    if(ZRemoteHits(&shot,3)!=1||ZRemoteHits(&shot,3)!=0)return 46;
    ZAuthorityReceive(0,packet(7,200,200,12|(2<<5)));
    if(ZRemoteHits(&shot,3))return 47;
    world.authority.turn=1;znet.sending=ZAuthorityPacket();
    if(znet.sending!=(((uint32_t)9<<20)|(7<<2)|(12<<5)))return 48;
    ZAuthoritySent();if(!world.authority.hits)return 49;
    ZAuthorityReceive(0,packet(7,200,200,12|(6<<5)));
    if(world.authority.hits)return 49;
    ZAuthorityReceive(0,packet(7,200,200,13|(2<<5)));
    if(ZRemoteHits(&shot,3)!=1)return 50;
    ZAuthorityReceive(0,packet(7,200,200,14|(2<<5)));
    if(world.authority.hits)return 51;
    /* A stale generation cannot kill a replacement; duplicate hits are harmless. */
    world.zombies[0].kill=0;
    ZAuthorityReceive(0,((uint32_t)9<<20)|2|(1<<5));
    if(world.zombies[0].kill!=0)return 52;
    ZAuthorityReceive(0,((uint32_t)9<<20)|2|(2<<5));
    ZAuthorityReceive(0,((uint32_t)9<<20)|2|(2<<5));
    if(world.zombies[0].kill!=1)return 53;
    if(ZAuthorityReceive(2,0)||ZAuthorityReceive(4,0)||ZAuthorityReceive(0,packet(8,900,200,3))||ZAuthorityReceive(0,(uint32_t)15<<20))return 54;
    /* All 32 zombies get a rendering turn, without changing simulation data. */
    ZBegin(2,1);ZAuthorityBegin();uint32_t seen=0;
    for(uint8_t i=0;i<32;i++){
        uint16_t x=60+(i&7)*12,y=150+(i>>3)*24;
        if(i<8){ZombieStruct *z=&world.zombies[i];z->kill=0;z->x=x;z->y=y;world.picture[z->sprite.nrsprite]=world.picture[z->sprite.nrsprite+1]=45;}
        else {RemoteZombie z={x,y,x,y,1,2,0,0,0};ZRemoteWrite(i-8,&z);}
    }
    uint32_t before=ZHash();
    for(uint8_t n=0;n<32;n++){
        ZPresent();
        for(uint8_t i=0;i<32;i++){
            int x=60+(i&7)*12-z_camera_x,y=150+(i>>3)*24-z_camera_y-TILE_HEIGHT;
            for(uint8_t j=1;j<31;j++)if(sprites[j].x==x&&sprites[j].y==y)seen|=(uint32_t)1<<i;
        }
    }
    if(seen!=0xffffffffUL||ZHash()!=before)return 55;
    if(sprites[0].x||sprites[0].y||sprites[0].tileIndex)return 70;
    /* This constant initializer also catches writes past Mode 2's scanline
     * buffer into .rodata, as happened when the empty sprite moved to X=166. */
    RemoteZombie smoothz={200,200,208,200,1,2,16,0,0};ZRemoteWrite(0,&smoothz);
    ZRemoteRead(0,&smoothz);if(smoothz.x!=200||smoothz.y!=200||smoothz.tx!=208||smoothz.left!=16)return 61;
    for(uint8_t i=0;i<8;i++){
        ZAuthorityTick();ZRemoteRead(0,&smoothz);
        if(smoothz.x!=200+(i+1)/2||smoothz.y!=200)return 62+i;
    }
    if(smoothz.x!=204)return 59;
    for(uint8_t i=0;i<8;i++)ZAuthorityTick();ZRemoteRead(0,&smoothz);
    if(smoothz.x!=208||smoothz.left)return 60;
    /* Every remote walking phase must stay below the gore tiles (58+). */
    for(uint8_t i=0;i<8;i++)world.zombies[i].kill=3;
    RemoteZombie empty={0};for(uint8_t i=0;i<24;i++)ZRemoteWrite(i,&empty);
    for(uint8_t body=0;body<4;body++)for(uint8_t frame=0;frame<18;frame++){
        RemoteZombie walking={100,166,100,166,1,2+body,0,0,0};ZRemoteWrite(0,&walking);
        world.game.frames=frame;ZPresent();uint8_t found=0;
        for(uint8_t j=1;j<31;j++)if(sprites[j].x==100-z_camera_x&&sprites[j].y==166-z_camera_y){
            uint8_t low=45+(body==2?5:body==3?8:11)-1;
            if(sprites[j].tileIndex<low||sprites[j].tileIndex>low+2)return 80;
            found=1;
        }
        if(!found)return 81;
    }
    /* A host spawn appears on another client. Collection suppresses refreshes
     * until a new generation, including a replacement at the same position. */
    znet.seat=0;PowerStruct *can=&world.game.powerups[0];
    *can=(PowerStruct){1,2,3,1,1,66,20};ZAuthorityPickupSpawn(0);
    uint32_t spawn=world.authority.pickup;
    for(uint8_t i=0;i<10;i++){
        if(ZAuthorityKey(packet(12,0,0,i))!=12+(i&3)||
           ZAuthorityKey(packet(13,0,0,i))!=12+(i&3))return 92;
    }
    for(uint8_t i=0;i<12;i++)if(ZAuthorityKey(packet(i,0,0,255))!=i)return 93;
    memset(can,0,sizeof *can);world.authority.pickup_generation[0]=0;znet.seat=1;
    if(!ZAuthorityReceive(0,spawn)||can->type!=1||can->megax!=1||can->megay!=2||can->x!=3||can->y!=1)return 82;
    ZAuthorityPickup(can);uint32_t collected=world.authority.pickup;
    ZAuthorityReceive(0,spawn);if(can->type)return 83;
    znet.seat=0;can->type=1;ZAuthorityReceive(1,collected);
    if(can->type||((world.authority.pickup>>20)&15)!=13)return 84;
    can->type=1;ZAuthorityPickupSpawn(0);spawn=world.authority.pickup;
    can->type=0;world.authority.pickup_generation[0]=1;znet.seat=1;
    ZAuthorityReceive(0,spawn);if(!can->type)return 85;
    if(ZAuthorityReceive(2,spawn)||ZAuthorityReceive(0,packet(12,128,0,0)))return 86;
    world.authority.turn=3;world.authority.dirty=255;world.authority.hits=0;
    if(ZAuthorityPacket()!=world.authority.pickup)return 87;
    /* Offline play retains its independent ten-slot population and rebase. */
    z_online=0;ZBegin(2,1);world.zombies[0].x=world.zombies[0].y=100;
    world.mains.x.s=2;world.mains.y.s=3;necromancer(world.zombies,&world.mains,&world.game,world.players);
    if(world.zombies[0].x!=98||world.zombies[0].y!=97)return 56;
    necromancer(world.zombies,&world.mains,&world.game,world.players);
    if(world.zombies[0].x!=98||world.zombies[0].y!=97)return 57;
    for(uint8_t i=0;i<32;i++)ritual(world.zombies,&world.game,&world.mains);
    if(world.game.zombies!=LOCAL_ZOMBIES)return 58;
    test_population_checks=1;return 0;
}
int main(void){
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
        uint8_t *end=(uint8_t*)(SP-32);
        for(uint8_t *p=&__bss_end;p<end;p++)*p=0xa5;
    }
    SetUserPostVsyncCallback(InputDeviceHandler);
    /* Input checks live in the smaller PERF fixture to fit the ROM limit. */
    if(test_error)goto done;
    test_phase=1;
    z_online=0;ZBegin(2,1234567);ZPresentationBegin();
    WaitVsync(1); /* Start shared SD/SPI initialization after section setup. */
    if(!ZSnapshotInit()){test_error=1;goto done;}
    test_error=check_population();if(test_error)goto done;
    /* Check generated collision tiles against the original visual renderer. */
    test_phase=2;
    for(uint8_t players=1;players<=2;players++){
      ZBegin(players,1234567);
      for(uint8_t my=0;my<=24;my+=6)for(uint8_t mx=0;mx<=12;mx+=3){
        world.mains.x.p=mx;world.mains.y.p=my;
        uint32_t before=ZHash();ZPresent();
        if(ZHash()!=before){test_error=7;goto done;}
        for(uint8_t y=players;y<32+players;y++)for(uint8_t x=0;x<32;x++){
            uint8_t tile=ZMapTile(&world.mains,x,y);
            if(tile!=vram[(uint16_t)y*32+x]){test_error=2;goto done;}
            uint8_t collision=(tile>=4&&tile<=7)?1:(tile>=15&&tile<63)?(tile<=35?2:1):0;
            if(mapcollide(&world.mains,(x+1)*TILE_WIDTH,(y+1)*TILE_HEIGHT)!=collision){test_error=36;goto done;}
            test_tiles++;
        }
        /* Independent oracle: retain the original geometry renderer here. */
        MainStruct legacy=world.mains;legacy.x.scrolled=legacy.y.scrolled=127;
        rendermap(&legacy);
        for(uint8_t y=players;y<32+players;y++)for(uint8_t x=0;x<32;x++)
            if(ZMapTile(&world.mains,x,y)!=vram[(uint16_t)y*32+x]){test_error=34;goto done;}
      }
    }
    test_error=check_cache();if(test_error)goto done;
    test_error=check_cameras();if(test_error)goto done;
    test_phase=5;
    test_phase=6;
done:
    {
        uint8_t *p=&__bss_end;
        while(p<(uint8_t*)(SP-32)&&*p==0xa5)p++;
        test_stack_gap=p-&__bss_end;
        if(test_stack_gap<24 && !test_error)test_error=33;
    }
    test_done();for(;;)WaitVsync(1);
}
