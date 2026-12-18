#include "Zombienator.h"
#include "zsnapshot.h"
#include "zinput.h"
#include "znetwork.h"
#include <stddef.h>
volatile uint32_t perf_logic_hash=2166136261UL;
volatile uint8_t perf_error;
__attribute__((noinline)) void perf_start(void){asm volatile("" ::: "memory");}
__attribute__((noinline)) void perf_done(void){asm volatile("" ::: "memory");}
#include <util/atomic.h>
extern volatile uint16_t joypad1_status_lo,joypad2_status_lo;
static uint8_t check_input(void){
    if(ZAimAngle(10,0)!=0||ZAimAngle(0,10)!=16||ZAimAngle(-10,0)!=32||
       ZAimAngle(0,-10)!=48||ZAimAngle(10,10)!=8)return 10;
    ZBegin(1,1);ZInputBegin(1);
    ZInputUpdateMouse(MOUSE_SIGNATURE,0x8203); /* right 3, up 2 */
    if(z_mouse_x!=75||z_mouse_y!=128)return 11;
    joypad1_status_lo=BTN_UP|BTN_SL;
    joypad2_status_lo=MOUSE_SIGNATURE|BTN_MOUSE_LEFT|0x0c00;
    uint16_t packet=ZSampleInput(0,0);
    ZDecodeInput(0,packet);
    if(!(packet&Z_INPUT_MOUSE)||world.players[0].joypad!=(BTN_UP|BTN_SL|BTN_SR))return 12;
    joypad1_status_lo=MOUSE_SIGNATURE|0x0c00;
    joypad2_status_lo=BTN_DOWN;
    ZDecodeInput(0,ZSampleInput(0,0));
    if(world.players[0].joypad!=BTN_DOWN)return 13;
    joypad2_status_lo=BTN_A|BTN_SR; /* pad aim still overrides mouse */
    if(ZSampleInput(0,0)!=(BTN_A|BTN_SR))return 14;
    ZInputBegin(0);joypad1_status_lo=BTN_UP;joypad2_status_lo=BTN_DOWN;
    ZInputUpdateMouse(MOUSE_SIGNATURE,0xffff);
    if(z_mouse_active||ZSampleInput(0,0)!=BTN_UP||ZSampleInput(1,1)!=BTN_DOWN)return 15;
    ZInputBegin(1);ZInputUpdateMouse(MOUSE_SIGNATURE,0x7f7f);
    if(z_mouse_x!=SCREEN_WIDTH-4||z_mouse_y!=Z_DISPLAY_HEIGHT-5)return 16;
    ZInputUpdateMouse(MOUSE_SIGNATURE,0xffff);ZInputUpdateMouse(MOUSE_SIGNATURE,0xffff);
    if(z_mouse_x!=3||z_mouse_y!=12)return 17;
    ZInputUpdateMouse(0,0xffff);
    if(z_mouse_active)return 18;
    for(uint8_t id=0;id<16;id++){
        ZInputBegin(1);
        ZInputUpdateMouse(((uint16_t)id<<12)|0x0fff,0x0101);
        if(z_mouse_active!=(id==8))return 19;
        if(z_mouse_x!=(id==8?73:72)||z_mouse_y!=(id==8?131:130))return 20;
    }
    ZInputUpdateMouse(0,0xffff); /* unplugging disables aim immediately */
    if(z_mouse_active)return 21;
    return 0;
}
static uint32_t packet(uint8_t kind,uint16_t x,uint16_t y,uint8_t flags){return (uint32_t)x|((uint32_t)(y/2)<<10)|((uint32_t)kind<<20)|((uint32_t)flags<<24);}
static uint8_t check_smoothing(void){
    RemoteZombie smoothz={208,200,208,200,1,2,0,0,0};
    /* A delayed same-generation update arriving across timestamp wrap must
     * converge without any frame jumping more than two pixels on either axis. */
    world.game.frames=1;smoothz.stamp=255;ZRemoteWrite(0,&smoothz);
    ZAuthorityReceive(1,packet(0,320,100,1|(2<<5)));
    for(uint8_t i=0;i<80;i++){
        uint16_t x=smoothz.x,y=smoothz.y;
        ZAuthorityTick();ZRemoteRead(0,&smoothz);
        if(smoothz.x<x||smoothz.x>x+2||smoothz.y>y||smoothz.y+2<y)return 88;
    }
    if(smoothz.x!=320||smoothz.y!=100||smoothz.left||smoothz.fraction)return 89;
    /* A second burst can reverse direction without snapping or stopping short. */
    ZAuthorityReceive(1,packet(0,200,200,1|(2<<5)));
    for(uint8_t i=0;i<120;i++){
        uint16_t x=smoothz.x,y=smoothz.y;
        ZAuthorityTick();ZRemoteRead(0,&smoothz);
        if(smoothz.x>x||smoothz.x+2<x||smoothz.y<y||smoothz.y>y+2)return 90;
    }
    if(smoothz.x!=200||smoothz.y!=200||smoothz.left||smoothz.fraction)return 91;
    return 0;
}
int main(void){
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){perf_error=check_input();}
    if(perf_error)goto done;
    SetUserPostVsyncCallback(InputDeviceHandler);
    z_online=1;znet.seat=0;znet.players=4;znet.active=15;znet.host=0;ZBegin(2,1234567);ZPresentationBegin();
    WaitVsync(1);
    if(!ZSnapshotInit()){perf_error=1;goto done;}
    ZAuthorityBegin();perf_error=check_smoothing();if(perf_error)goto done;
    ZAuthorityBegin();world.authority.dirty=0;
    for(uint8_t i=0;i<8;i++)ritual(world.zombies,&world.game,&world.mains);
    for(uint8_t i=0;i<24;i++){RemoteZombie z={80+(i%8)*6,140+(i/8)*24,100+(i%8)*6,160+(i/8)*24,1,2,16,0,0};ZRemoteWrite(i,&z);}
    perf_start();
    for(uint16_t f=0;f<256;f++){
        uint16_t p0=BTN_SR|((f/32)&1?BTN_RIGHT:BTN_LEFT);
        world.local.life=3;world.local.flags=PLAYERHURT;
        ZOnlineStep(p0);ZPresent();
        znet.sending=ZAuthorityPacket();ZAuthoritySent();
        /* Ignore cached drawing data when comparing gameplay across versions. */
        const uint8_t *p=(const uint8_t*)&world;
        for(uint16_t i=0;i<sizeof world-sizeof world.picture;i++)
            perf_logic_hash=(perf_logic_hash^p[i])*16777619UL;
    }
done:perf_done();for(;;)WaitVsync(1);
}
