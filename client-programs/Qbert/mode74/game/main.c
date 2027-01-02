#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stddef.h>
#include "renderer.h"
#include "network.h"
#include "audio.h"
/* Catalog release marker: magic[8], Room ID[8], little-endian build[4]. */
const u8 qbert_rom_identity[20] __attribute__((used,section(".progmem.data.uzromid")))="UZROMID1QBERTN74\003\000\000";
const u16 stock_layout[] PROGMEM={sizeof(QbertGame),offsetof(QbertGame,frame),offsetof(QbertGame,objects),16,0,1,offsetof(QbertGame,input),offsetof(QbertGame,input2)};
volatile u16 stock_frames,stock_ticks,stock_field_crossings;
volatile u16 stock_net_fields,stock_net_starved,stock_net_catchups;
volatile u8 stock_screen,stock_mode;
void StockDrawStarted(void) __attribute__((noinline));
void StockPresented(void) __attribute__((noinline));
void StockDrawStarted(void){__asm__ __volatile__("" ::: "memory");}
void StockPresented(void){__asm__ __volatile__("" ::: "memory");}
static void Present(u8 selection){
    u16 field=GetVsyncCounter();StockDrawStarted();
    if(stock_screen==1||(stock_screen==2&&qbert_net.local_mask&&!qbert_net.error))StockDraw();
    else if(stock_screen==2)StockLobby(qbert_net.error);
    else StockMenu(stock_mode,selection);
    if(GetVsyncCounter()!=field)stock_field_crossings++;
    stock_frames++;StockPresented();
}
int main(void){
    StockVideoInit();NesAudioInit();QbertInit();u16 old=0,last=GetVsyncCounter(),drawn=last;
    u8 selection=0,network_steps=0;
    for(;;){
        if(stock_screen!=2){WaitVsync(1);StockRestoreGame();}else QbertNetPoll();
        u16 now=GetVsyncCounter(),pad=ReadJoypad(0),hit=pad&~old;old=pad;
        if(!stock_screen){
            if(hit&BTN_B)stock_mode=(stock_mode+1)%9;
            if(hit&(BTN_UP|BTN_DOWN|BTN_SELECT))selection^=1;
            NesAudioFrame();
            if((u16)(now-drawn)>=1){Present(selection);drawn=now;}
            if(nes_audio_ready&&(hit&(BTN_A|BTN_START))){
                StockRestoreGame();
                if(selection){stock_screen=2;Present(selection);QbertNetBegin(stock_mode);}
                else{StockSetFocus(0);QbertStartNetworkGame(stock_mode,0x12345678);stock_screen=1;last=now;}
            }
        }else if(stock_screen==1){
            u16 elapsed=now-last;last=now;if(elapsed>4)elapsed=4;
            QbertPollControllers();while(elapsed--){QbertTick();stock_ticks++;}
            NesAudioFrame();
            if(QbertGetGame()->state==QBERT_GS_TITLES||(pad&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT)){stock_screen=0;NesSoundRequest(0);NesSoundRequest(53);}
            if((u16)(now-drawn)>=1){Present(selection);drawn=now;}
        }else{
            u8 fresh=GetVsyncFlag();
            if(fresh||(qbert_net.local_mask&&!qbert_net.applied))StockRestoreGame();
            u8 progress=QbertNetAdvance(QbertPackPad(pad),fresh);
            if(progress&QBERT_NET_CONNECTED){network_steps=0;StockSetFocus(qbert_net.local_mask);}
            if(progress&QBERT_NET_STEPPED){stock_ticks++;network_steps++;}
            if(fresh){
                ClearVsyncFlag();
                /* The fresh flag is the field fence. GetVsyncCounter changes
                 * inside blanking and can repeat across adjacent presents. */
                NesAudioFrame();
                if(qbert_net.local_mask&&qbert_net.ticks>=64){
                    stock_net_fields++;
                    if(!network_steps)stock_net_starved++;
                    else if(network_steps>1)stock_net_catchups++;
                }
                network_steps=0;
                /* The stock flag is already a once-per-field presentation
                 * fence. The counter advances inside blanking and must not
                 * suppress this frame when a checksum crosses line zero. */
                QbertNetPoll();QbertNetPause();Present(selection);drawn=now;
            }
            if(((!qbert_net.local_mask||qbert_net.error)&&(hit&BTN_B))||(pad&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT)){QbertNetPause();UCSR0B=0;stock_screen=0;NesSoundRequest(0);NesSoundRequest(53);}
            if(qbert_net.error&&(hit&BTN_START)){Present(selection);QbertNetBegin(stock_mode);}
        }
    }
}
