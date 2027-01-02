#include "CacheBench.h"
#include "BoardCache.h"
#include <avr/io.h>
#include <stddef.h>
const u16 native_cache_layout[] PROGMEM={offsetof(QbertGame,tile_state),offsetof(QbertGame,layout_index)};
extern const QbertTileState *Mode74GameTileAt(u8 x,u8 y);
static M74BoardCache cache;
static u8 scratch[32];
static u8 board_changed;
void QbertPlatformTileChanged(s16 world_y){(void)world_y;board_changed=1;}
volatile u8 native_cache_sweep,native_cache_error;
volatile u16 native_cache_rebuilt,native_cache_pending,native_cache_steps;
static inline u8 Spi(u8 v){SPDR=v;while(!(SPSR&_BV(SPIF))){}return SPDR;}
static void Begin(u8 command,u16 address){
    address+=0x4000;PORTA&=~_BV(PA4);Spi(command);Spi(0);Spi(address>>8);Spi(address);
}
static void Read(void *ctx,u16 address,u8 *data,u8 count){
    (void)ctx;Begin(3,address);while(count--)*data++=Spi(255);PORTA|=_BV(PA4);
}
static void Write(void *ctx,u16 address,const u8 *data,u8 count){
    (void)ctx;Begin(2,address);while(count--)Spi(*data++);PORTA|=_BV(PA4);
}
static const M74CacheIO io={0,Read,Write};
u16 ReadJoypad(u8 player){(void)player;return 0;}
void NativeCacheBenchInit(void){
    DDRD|=_BV(PD6);PORTD|=_BV(PD6);DDRA|=_BV(PA4);PORTA|=_BV(PA4);
    DDRB|=_BV(PB4)|_BV(PB5)|_BV(PB7);DDRB&=~_BV(PB6);PORTB|=_BV(PB4);
    SPCR=_BV(SPE)|_BV(MSTR);SPSR=_BV(SPI2X);
    PORTA&=~_BV(PA4);Spi(1);Spi(64);PORTA|=_BV(PA4);
    QbertStartNetworkGame(QBERT_GM_CLASSIC,0x12345678);
    Mode74CacheReset(&cache);
}
void NativeCacheBenchStep(void){
    QbertGame *g=QbertGetGame();
    board_changed=0;
    for(u8 tick=0;tick<2;tick++){
        u8 a=(native_cache_steps/19)&3,b=(native_cache_steps/31)&3;
        QbertSetPlayerInput(0,a==0,a==1,a==2,a==3,0,0);
        QbertSetPlayerInput(1,b==3,b==2,b==1,b==0,0,0);QbertTick();
    }
    s16 camera_x=g->camerax,camera_y=g->cameray;
    if(native_cache_sweep==1){g->camerax+=8*(native_cache_steps&1);g->cameray+=4*(native_cache_steps&2);}
    if(native_cache_sweep==2)Mode74CacheReset(&cache);
    Mode74CachePrepareKnown(&cache,&io,g,Mode74GameTileAt,board_changed);
    native_cache_rebuilt=Mode74CacheRebuild(&cache,&io,g,Mode74GameTileAt,289,scratch);
    native_cache_pending=Mode74CachePending(&cache);
    if(native_cache_pending)native_cache_error=1;
    g->camerax=camera_x;g->cameray=camera_y;
    native_cache_steps++;
}
