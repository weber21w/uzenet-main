#include "Qbert.h"
#include "QbertVideo.h"
#include "QbertCoproc.h"
#include "QbertClock.h"
#include "network/QbertNet.h"
const u8 qbert_rom_identity[] __attribute__((used,section(".uzromid"))) = "UZROMID1QBERTCP1";
static QbertClock clock;
static u8 batch,local_active,background_ticks;
/* A completed drawing list owns its snapshot. Advance local simulation
 * while that snapshot waits for SPI repair/blanking, with receive paused. */
void QbertBackgroundWork(void) {
    QbertUartPoll();
    if(!local_active || background_ticks==QBERT_MAX_BATCH)return;
    QbertClockPoll(&clock,GetVsyncCounter());
    if(clock.due){
        QbertUartPoll();
        QbertUartSettle();
        QbertPollControllers();QbertClockConsume(&clock);QbertTick();
        background_ticks++;
    }
}
void QbertFramePresented(void) __attribute__((noinline));
void QbertFrameVerified(void) __attribute__((noinline));
void QbertFrameVerified(void) {__asm__ __volatile__("" ::: "memory");}
void QbertFramePresented(void) {
    __asm__ __volatile__("" ::: "memory");
    if(qbert_verify_request){qbert_verify_request=0;QbertCoprocVerifyFront();QbertFrameVerified();}
}
static void Present(void) {
    background_ticks=batch;
    if(!QbertCoprocPresent())return;
    QbertFramePresented();
}
static void Menu(u8 selection,u8 mode) {
    QbertPlatformClear(0);
    QbertVideoLogo(28,7);
    QbertVideoTextFlash(42,28,PSTR("COOPERATIVE"),6);
    QbertPlatformSprite(201,29,40,3,4,0);
    QbertPlatformSprite(204,71,40,3,4,0);
    QbertVideoTextFlash(24,77,PSTR("CLASSIC"),mode==QBERT_GM_CLASSIC?7:5);
    QbertVideoTextFlash(64,77,PSTR("ADVENTURE"),mode==QBERT_GM_ADVENTURE?7:5);
    QbertVideoTextFlash(30,85,PSTR("2021 PAUL HAMMOND"),5);
    QbertVideoTextFlash(16,94+selection*14,PSTR(">"),10);
    QbertVideoTextFlash(34,94,PSTR("LOCAL PAIR"),selection==0?7:5);
    QbertVideoTextFlash(28,108,PSTR("UZENET ONLINE"),selection==1?7:5);
    QbertVideoTextFlash(26,121,PSTR("A START  B MODE"),6);
}
int main(void) {
    u8 screen=0,selection=0,mode=QBERT_GM_CLASSIC;
    u16 old=0;
    u16 requested=0;
    QbertVideoInit();
    QbertClockReset(&clock,GetVsyncCounter());
    for(;;) {
        /* Controller latch/clock delays can straddle the scanout ISR tail.
         * Stop and drain the fast UART before sampling a physical pad;
         * NetPoll reopens PA7 after the sample is complete. */
        if(screen==2 && qbert_cp_ready==2)QbertNetPause();
        u16 buttons=ReadJoypad(0),hit=buttons&~old;old=buttons;
        local_active=screen==1;
        if(screen==0) {
            if(hit&(BTN_DOWN|BTN_UP|BTN_SELECT))selection^=1;
            if(hit&BTN_B)mode^=1;
            Menu(selection,mode);Present();
            if(hit&(BTN_A|BTN_START)) {
                if(selection){
                    QbertPlatformClear(0);
                    QbertVideoTextFlash(30,48,PSTR("CONNECTING..."),10);Present();
                    QbertCoprocExit();QbertNetBegin(mode);screen=2;
                } else {
                    QbertInit();QbertStartGame(mode);screen=1;
                    QbertClockReset(&clock,GetVsyncCounter());batch=0;
                }
            }
        } else if(screen==1) {
            QbertClockPoll(&clock,GetVsyncCounter());
            if(clock.due) {
                QbertPollControllers();QbertClockConsume(&clock);QbertTick();batch++;
                QbertClockPoll(&clock,GetVsyncCounter());
                if(!clock.due || batch==QBERT_MAX_BATCH) {
                    QbertVideoDrawScene(PSTR("LOCAL"),0);Present();batch=0;
                }
            }
            if((buttons&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT))screen=0;
        } else {
            QbertNetPoll();
            QbertClockPoll(&clock,GetVsyncCounter());
            /* A missing peer pauses simulation. Do not bank seconds of
             * catch-up work while waiting for its next input grant. */
            if(qbert_net.local_mask && !qbert_net.applied &&
               (u16)(GetVsyncCounter()-requested)>=4)
                QbertClockReset(&clock,GetVsyncCounter());
            u8 progress=QbertNetAdvance(QbertPackPad(buttons),clock.due!=0);
            if(progress & QBERT_NET_CONNECTED) {
                QbertClockReset(&clock,GetVsyncCounter());batch=0;
            }
            if(progress & QBERT_NET_REQUESTED) {
                QbertClockConsume(&clock);requested=GetVsyncCounter();
            }
            if(progress & QBERT_NET_STEPPED) {
                batch++;QbertClockPoll(&clock,GetVsyncCounter());
                if(!clock.due || batch==QBERT_MAX_BATCH) {
                    QbertNetQuiesce();QbertVideoDrawScene(PSTR("ONLINE"),qbert_net.local_mask);Present();batch=0;
                }
            }
            if(qbert_net.pad.phase==UMP_FAILED) {
                if(hit&BTN_START){QbertNetBegin(mode);}
                WaitVsync(1);
            }
        }
    }
}
