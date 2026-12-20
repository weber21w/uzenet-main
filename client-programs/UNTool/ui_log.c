#include "vsync_ticks.h"
#include "flash_text.h"
#include "input_keyboard.h"
#include "ui_log.h"
#include "diag_hook.h"
#include "spiram.h"
#include <stdio.h>
#include <string.h>
#include "video_sync.h"
#include "esp_mode.h"

#define UI_W ((u8)SCREEN_TILES_H)
#define UI_H ((u8)SCREEN_TILES_V)
#define UI_X0 ((u8)UI_ORIGIN_X)
#define UI_VISIBLE_W ((u8)UI_TEXT_WIDTH)
#define UI_LOG_Y0 ((u8)4)
#define UI_LOG_LINES ((u8)(UI_H-8))

static u8 g_count,progress_active,log_frame;
static u8 esp_mode;
u8 EspModeGet(void){return esp_mode;}
static u16 progress_tick;
static u16 elapsed_seconds,stage_start;
static u8 partial_second;
static u16 ticks(void){return VsyncTicks();}

extern u8 vram[];

static u8 ascii_tile(char c){
	if((u8)c<32u) return (u8)' ';
	if((u8)c>126u) return (u8)'?';
	return (u8)c;
}

static inline __attribute__((always_inline)) u16 vram_offset(u8 x,u8 y){
	return (u16)y*(u16)UI_W+(u16)UI_X0+(u16)x;
}

static void clear_row(u8 y){
	if(y>=UI_H) return;
	u16 offset=vram_offset(0,y);
	for(u8 x=1;x<UI_VISIBLE_W-2;x++)
		vram[offset+x]=(u8)' ';
}
void __attribute__((noinline)) UiClearRow(u8 row){clear_row(row);}

static void mode_status(void){
    static const char labels[][12] PROGMEM={"ESP:UNKNOWN","ESP:AT     ","ESP:TUNNEL ","ESP:ROM    "};
    UiPrint_P(progress_active?UI_PROGRESS_MODE_X:55,progress_active?0:23,labels[esp_mode]);
}
void EspModeSet(u8 mode){
    if(mode>ESP_MODE_ROM)mode=ESP_MODE_UNKNOWN;
    if(mode==esp_mode)return;
    esp_mode=mode;
    if(DiagModeChanged)DiagModeChanged(mode);
    mode_status();
}

void UiSettingsLoad(void) __attribute__((weak));
void UiClear(void){
    if(UiSettingsLoad)UiSettingsLoad();
    progress_active=log_frame=0;
	ClearVram();
	memset(vram,' ',(u16)UI_W*UI_H);
    mode_status();
}

void UiSelection(u8 row,u8 selected){
    if(row>=UI_H)return;
    vram[vram_offset(UI_SELECTION_LEFT,row)]=selected?'>':' ';
    vram[vram_offset(UI_SELECTION_RIGHT,row)]=selected?'<':' ';
}

void UiPrint(u8 x,u8 y,const char* s){
	if(y>=UI_H) return;
	while(*s && x<(log_frame&&y>=2&&y<21?UI_VISIBLE_W-3:UI_VISIBLE_W))
		vram[vram_offset(x++,y)]=ascii_tile(*s++);
}

void UiCopy_P(char* dst,u8 size,PGM_P s){
	u8 n=0;
	if(!size) return;
	while(n<(u8)(size-1)){
		char c=(char)pgm_read_byte(s++);
		if(!c) break;
		dst[n++]=c;
	}
	dst[n]=0;
}

void UiPrint_P(u8 x,u8 y,PGM_P s){
	if(y>=UI_H) return;
	while(x<(log_frame&&y>=2&&y<21?UI_VISIBLE_W-3:UI_VISIBLE_W)){
		char c=(char)pgm_read_byte(s++);
		if(!c) break;
		vram[vram_offset(x++,y)]=ascii_tile(c);
	}
}

void UiFrame_P(PGM_P title,u8 bottom){
    u8 right=UI_VISIBLE_W-2;
    if(bottom>=UI_H)bottom=UI_H-1;
    for(u8 x=0;x<=right;x++){
        vram[vram_offset(x,1)]=(x&&x<right)?'-':'+';
        vram[vram_offset(x,bottom)]=(x&&x<right)?'-':'+';
    }
    for(u8 y=2;y<bottom;y++){
        vram[vram_offset(0,y)]='|';vram[vram_offset(right,y)]='|';
    }
    vram[vram_offset(2,1)]=' ';
    u8 x=3;for(;x<right-1;x++){char c=pgm_read_byte(title++);if(!c)break;vram[vram_offset(x,1)]=ascii_tile(c); }
    vram[vram_offset(x,1)]=' ';
}

/* Set when the user already chose Back: the next UiLogWait returns at once.
 * A new log clears it, so it can never skip an unrelated screen. */
static u8 dismissed;
void UiLogDismiss(void){dismissed=1;}
void UiLogClear(const char* title){
	dismissed=0;
	UiClear();
	log_frame=1;UiFrame_P(PSTR("Status"),21);
	UiPrint(2,2,title);
	g_count=0;
}

void UiLogClear_P(PGM_P title){
	dismissed=0;
	UiClear();
	log_frame=1;UiFrame_P(PSTR("Status"),21);
	UiPrint_P(2,2,title);
	g_count=0;
}

static u8 log_row(void){
	if(g_count>=UI_LOG_LINES){
		for(u8 row=0;row<(u8)(UI_LOG_LINES-1);row++){
			u16 dst=vram_offset(0,(u8)(UI_LOG_Y0+row));
			u16 src=vram_offset(0,(u8)(UI_LOG_Y0+row+1));
			for(u8 x=0;x<UI_VISIBLE_W;x++)
				vram[dst+x]=vram[src+x];
		}
		clear_row((u8)(UI_LOG_Y0+UI_LOG_LINES-1));
		g_count=UI_LOG_LINES-1;
	}
    return UI_LOG_Y0+g_count++;
}
void UiLogAdd(const char* s){
    UiPrint(2,log_row(),s);
    WaitVsync(1);
}
void UiLogAdd_P(PGM_P s){
    UiPrint_P(2,log_row(),s);
    WaitVsync(1);
}

/* Mode 80 uses scanlines, despite the old public prototype's parameter name.
 * Keep sync timing unchanged; render one text row (8 lines), centered within
 * the normal 24-row display. Restore before any prompts/results are shown. */
u8 UiInProgress(void){return progress_active;}
void __attribute__((noinline)) UiProgressBegin(void){
    UiClear(); g_count=0;
    UI_PRINT(2,0,"Working...");
    progress_active=1; progress_tick=ticks(); elapsed_seconds=stage_start=partial_second=0;
    mode_status();
    WaitVsync(1);
    VideoSyncSetRendering(112,8);
}
void __attribute__((noinline)) UiProgressUpdate(const char* text){
    /* Reserve independent columns so stage updates cannot erase statistics. */
    for(u8 x=14;x<41;x++){
        /* Progress strings are internal ASCII, not serial input. */
        vram[vram_offset(x,0)]=*text?(u8)*text++:' ';
    }
    /* No frame wait: SD/UART work may continue immediately. */
}
void UiProgressUpdateCount(const char* text,u16 current,u16 total){
    char count[12],line[28];
    sprintf_P(count,PSTR("%u/%u"),current,total);
    /* The stage occupies 27 columns. Trim its label, never its counter. */
    u8 label=26u-(u8)strlen(count);
    snprintf_P(line,sizeof(line),PSTR("%.*s %s"),(int)label,text,count);
    UiProgressUpdate(line);
}
void __attribute__((noinline)) UiProgressStats(u16 kib,u16 total_kib){
    if(!progress_active) return;
    u16 now=ticks();
    vram[vram_offset(11,0)]=pgm_read_byte(PSTR("|/-\\")+((now/15)&3));
    u16 delta=(u16)(now-progress_tick);
    progress_tick=now;
    u16 seconds=delta/60;
    partial_second+=delta%60;
    if(partial_second>=60){ partial_second-=60; seconds++; }
    if(seconds>65535u-elapsed_seconds) elapsed_seconds=65535u;
    else elapsed_seconds+=seconds;
    if(total_kib && !kib) stage_start=elapsed_seconds;
    seconds=elapsed_seconds-stage_start;
    char text[32]; /* longest: "65535s 65535 KiB/s ETA 65535s" (29) */
    if(total_kib && seconds && kib>=seconds){
        u16 rate=kib/seconds;
        u16 eta=(total_kib-kib)/rate;
        sprintf_P(text,PSTR("%us %u KiB/s ETA %us"),elapsed_seconds,rate,eta);
    }else sprintf_P(text,PSTR("%us"),elapsed_seconds);
    for(u8 x=42;x<UI_PROGRESS_MODE_X;x++) vram[vram_offset(x,0)]=' ';
    text[UI_PROGRESS_MODE_X-43]=0;
    UiPrint(42,0,text);
}
void __attribute__((noinline)) UiProgressEnd(void){
    UiProgressStats(0,0);
    progress_active=0;
    /* Scratch data must never appear when the full text display returns. */
    memset(vram+UI_W,' ',(u16)UI_W*(UI_H-1));
    for(u8 x=UI_PROGRESS_MODE_X;x<UI_VISIBLE_W;x++)vram[vram_offset(x,0)]=' ';
    mode_status();
    WaitVsync(1);
    VideoSyncSetRendering(20,SCREEN_TILES_V*8);
}

u8* UiProgressWorkspace(void){
    if(!progress_active || (u16)UI_W*(UI_H-8)<1024) return 0;
    return vram+(u16)UI_W*8;
}

void UiLogWait(void){
	if(dismissed){dismissed=0;return;}
	UI_PRINT(2,UI_FOOTER_Y,"[ (A)[1] Continue ]");
    InputWaitA();
}

/* Mode 80 CP437 upper/lower blocks: one 8-pixel-wide module per tile,
 * two 4-scanline modules vertically. Include four white modules of quiet zone. */
/* Nonzero for a black module (callers only test it). */
static u8 AFTER_M80_TABLES qr_black(u16 address,u8 x,u8 y){
    x=(u8)(x-4); y=(u8)(y-4);          /* the quiet zone wraps above 36 */
    if(x>=37 || y>=37) return 0;
    u16 bit=(u16)y*37+x;
    return SpiRamReadU8(1,(u16)(address+(bit>>3)))&(u8)(0x80u>>(bit&7));
}
void UiPairQr(u16 address){
    for(u8 y=0;y<46;y+=2){
        for(u8 x=0;x<45;x++){
            u8 top=qr_black(address,x,y),bottom=qr_black(address,x,(u8)(y+1));
            u8 tile=top?(bottom?32:220):(bottom?223:219);
            vram[vram_offset(x,(u8)(y/2))]=tile;
        }
    }
}
