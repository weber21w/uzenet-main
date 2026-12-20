#include <avr/pgmspace.h>
#include <stdio.h>
#include <string.h>
#include <uzebox.h>
#include "spiram.h"
#include "Network.h"
#include "RomUpdater.h"
#include "Source.h"
#include "Radio.h"
extern u8 vram[];
const char UN_ROM_IDENTIFIER[] PROGMEM="ROMUPDAT";
#define MARKS 0xc900u
#define ROWS 10u
static u16 cursor,active;
static u8 screen,stop_after,recovery;
static u16 previous;
static u8 physical_x(u8 x){
#if RU_FAST_VIDEO
    return x<20?x:(x<36?x+4:(x<52?x+8:x+12));
#else
    return x;
#endif
}
#if RU_FAST_VIDEO
#define UI_WIDTH 68
extern volatile u8 ru_uart_flags,ru_uart_overflows;
#else
#define UI_WIDTH 80
#endif
static void text(u8 x,u8 y,const char *s){while(*s&&x<UI_WIDTH-1)vram[(u16)y*80+physical_x(x++)]=*s++;}
static void text_P(u8 x,u8 y,PGM_P s){u8 c;while((c=pgm_read_byte(s++))&&x<UI_WIDTH-1)vram[(u16)y*80+physical_x(x++)]=c;}
static void clear(void){
#if RU_FAST_VIDEO
    /* Never erase service markers while an active scanline can see VRAM. */
    for(u8 y=0;y<22;y++){
        u8 *row=vram+(u16)y*80;
        memset(row,' ',20);memset(row+24,' ',16);
        memset(row+44,' ',16);memset(row+64,' ',16);
    }
#else
    memset(vram,' ',80*22);
#endif
}
static u8 marked(u16 i){return SpiRamReadU8(0,MARKS+i);}
static void mark(u16 i,u8 v){SpiRamWriteU8(0,MARKS+i,v);}
static void all(u8 v){for(u16 i=0;i<US_ROM_MAX_ENTRIES;i++)mark(i,v&&i<RomUpdater_Count());}
void Uzenet_OnTunnelFrame(u8 tid,u16 src,u8 len){if(tid==5)RomUpdater_OnTunnelFrameSpi(src,len);}
static u16 estimated_rate(void){return https_source ? RU_BAUD/20UL : 5000;}
static void __attribute__((noinline)) draw(void){
    char line[84];u16 count=RomUpdater_Count(),chosen=0;u32 total=0;
    clear();text_P(2,0,PSTR("ROM UPDATER - DEVELOPMENT BUILD"));
    text_P(2,1,https_source?PSTR("SOURCE: HTTPS DOWNLOADS"):PSTR("SOURCE: PREFERRED UZENET SERVER"));
    RomUpdater_CopyStatus(line,64);text(2,2,line);
    text_P(2,4,PSTR("     ROM                             KiB       EST. SECONDS"));
    u16 top=(cursor/ROWS)*ROWS;
    for(u8 row=0;row<ROWS;row++){
        u16 i=top+row;if(i>=count)break;
        char label[29];RomUpdater_CopyLabel(i,label,sizeof(label));
        u32 size=RomUpdater_Size(i),rate=estimated_rate();
        snprintf_P(line,sizeof(line),PSTR("%c [%c] %-28s %7lu     ~%lu"),
            i==cursor?'>':' ',marked(i)?'X':' ',label,(unsigned long)((size+1023)/1024),
            (unsigned long)((size+rate-1)/rate));text(2,5+row,line);
        if(!https_source)Uzenet_Update();
    }
    for(u16 i=0;i<count;i++)if(marked(i)){++chosen;total+=(RomUpdater_Size(i)+1023)/1024;}
    snprintf_P(line,sizeof(line),PSTR("%u/%u selected   %lu KiB   ~%lu sec plus SD verification"),chosen,count,
        (unsigned long)(total),(unsigned long)(((total/estimated_rate())*1024UL+(total%estimated_rate())*1024UL/estimated_rate())));
    text(2,16,line);
    if(recovery)text_P(2,18,PSTR("PENDING RECOVERY: START retries pinned build; reload original manifest first"));
    else if(screen==1)text_P(2,18,PSTR("START: confirm update selected files     B: return to selection"));
    else if(screen==2){
        snprintf_P(line,sizeof(line),PSTR("UPDATING: %u%%   B: stop after this file%s"),RomUpdater_Progress(),stop_after?" (requested)":"");text(2,18,line);
    }else{
        text_P(2,18,PSTR("UP/DOWN: scroll  LEFT/RIGHT: page  A: toggle  X: all  Y: none"));
        text_P(2,19,PSTR("START: review downloads   SELECT: refresh / reconnect"));
    }
#if RU_FAST_VIDEO
    snprintf_P(line,sizeof(line),PSTR("224K EXPERIMENTAL  UART errors:%02X  overflow:%u"),ru_uart_flags&0x1c,ru_uart_overflows);
    text(2,21,line);
#else
    text_P(2,21,PSTR("BL5 + 128K SPI RAM. Preallocate SD files: tools/prepare_sd.py."));
#endif
}

void RomUi_TransferProgress(u32 current,u32 total){
    char line[64];
    snprintf_P(line,sizeof(line),PSTR("HTTPS: %lu / %lu KiB (%u%%)   B: stop after file"),
        (unsigned long)(current/1024),(unsigned long)(total),
        (unsigned)((uint64_t)current*100u/total));
    text(2,18,line);
    if(ReadJoypad(0)&BTN_B)stop_after=1;
}

static void next(void){
    while(active<RomUpdater_Count()&&!marked(active))++active;
    if(active>=RomUpdater_Count()||stop_after){screen=4;return;}
    if(!Uzenet_IsNetReady()){screen=3;return;}
    cursor=active;RomUpdater_Select(active);RomUpdater_ActivateSelection();
}
int main(void){
    clear();text_P(2,3,PSTR("ROM UPDATER - SELECT SOURCE"));
    text_P(2,6,PSTR("A: Preferred Uzenet server (UNTool configured)"));
    text_P(2,8,PSTR("B: HTTPS uzenet.us / custom ROMUPD.CFG"));
    text_P(2,11,PSTR("HTTPS requires a trusted server CA in the selected ESP certificate slot."));
    u8 banks=SpiRamInitGetSize();
    if(banks<2){text_P(2,14,PSTR("128 KiB SPI RAM REQUIRED"));for(;;)WaitVsync(1);}
    Radio_Init(banks);RomUpdater_Init(banks);all(0);
    while(!(ReadJoypad(0)&(BTN_A|BTN_B)))WaitVsync(1);
    https_source=(ReadJoypad(0)&BTN_B)!=0;
    while(ReadJoypad(0)&(BTN_A|BTN_B))WaitVsync(1);
    text_P(2,14,PSTR("Connecting..."));
    if(https_source){
        if(!Https_Init()){
            char error[64];RomUpdater_CopyStatus(error,sizeof(error));text(2,16,error);
            text_P(2,18,PSTR("Check configuration and reset to retry."));for(;;)WaitVsync(1);
        }
    }else Uzenet_Init();
    (void)RomUpdater_RecoverPending();recovery=RomUpdater_Pending();
    u8 requested=0;u16 last_draw=0;
    for(;;){
        Uzenet_Update();
        if(!requested&&Uzenet_IsNetReady()&&Uzenet_TxIdle()){
            RomUpdater_Refresh();requested=1;
        }
        if(https_source)Https_Tick();
        RomUpdater_Tick();
        if(screen==2&&!RomUpdater_OwnsBank1()){
            if(recovery){
                recovery=RomUpdater_Pending();screen=recovery?3:4;
                if(!recovery){all(0);requested=0;}
            }else if(RomUpdater_State(active)==US_ROM_STATE_CURRENT&&!RomUpdater_Pending()){
                mark(active,0);++active;next();
            }else {screen=3;recovery=RomUpdater_Pending();}
        }
        u16 held=ReadJoypad(0),pressed=held&~previous;previous=held;
        if(screen==2){if(pressed&BTN_B)stop_after=1;}
        else if(pressed&BTN_SELECT){
            all(0);cursor=0;screen=0;requested=0;
            if(!https_source&&!Uzenet_IsNetReady())Uzenet_Retry();
        }else if(screen==1){
            if(pressed&BTN_B)screen=0;
            if(pressed&BTN_START){screen=2;active=0;stop_after=0;next();}
        }else if(recovery){
            if((pressed&BTN_START)&&RomUpdater_CatalogReady()){
                screen=2;RomUpdater_ActivateSelection();
            }
        }else if(RomUpdater_CatalogReady()){
            u16 count=RomUpdater_Count();
            if((pressed&BTN_UP)&&cursor)--cursor;
            if((pressed&BTN_DOWN)&&cursor+1<count)++cursor;
            if(pressed&BTN_LEFT)cursor=cursor>=ROWS?cursor-ROWS:0;
            if((pressed&BTN_RIGHT)&&count)cursor=(u16)cursor+ROWS<count?cursor+ROWS:count-1;
            if((pressed&BTN_A)&&count)mark(cursor,!marked(cursor));
            if(pressed&BTN_X)all(1);
            if(pressed&BTN_Y)all(0);
            if(pressed&BTN_START)screen=1;
        }
        if(pressed||(u16)(GetVsyncCounter()-last_draw)>=15){draw();last_draw=GetVsyncCounter();}
        if(https_source)WaitVsync(1);else Uzenet_WaitVsyncPump();
    }
}
