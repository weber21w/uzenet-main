#include "ui_log.h"

#define UI_W ((u8)SCREEN_TILES_H)
#define UI_H ((u8)SCREEN_TILES_V)
#define UI_X0 ((u8)1)
#define UI_VISIBLE_W ((u8)(UI_W-2))
#define UI_LOG_Y0 ((u8)4)
#define UI_LOG_LINES ((u8)(UI_H-8))

static u8 g_count;

extern u8 vram[];

static u8 ascii_tile(char c){
	if((u8)c<32u) return (u8)' ';
	if((u8)c>126u) return (u8)'?';
	return (u8)c;
}

static u16 vram_offset(u8 x,u8 y){
	return (u16)y*(u16)UI_W+(u16)UI_X0+(u16)x;
}

static void clear_row(u8 y){
	if(y>=UI_H) return;
	u16 offset=vram_offset(0,y);
	for(u8 x=0;x<UI_VISIBLE_W;x++)
		vram[offset+x]=(u8)' ';
}

void UiClear(void){
	ClearVram();
	for(u8 y=0;y<UI_H;y++)
		clear_row(y);
}

void UiPrint(u8 x,u8 y,const char* s){
	if(y>=UI_H) return;
	while(*s && x<UI_VISIBLE_W)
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
	while(x<UI_VISIBLE_W){
		char c=(char)pgm_read_byte(s++);
		if(!c) break;
		vram[vram_offset(x++,y)]=ascii_tile(c);
	}
}

void UiLogClear(const char* title){
	UiClear();
	UiPrint(2,2,title);
	g_count=0;
}

void UiLogClear_P(PGM_P title){
	UiClear();
	UiPrint_P(2,2,title);
	g_count=0;
}

void UiLogAdd(const char* s){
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
	UiPrint(2,(u8)(UI_LOG_Y0+g_count),s);
	g_count++;
	WaitVsync(1);
}

void UiLogAdd_P(PGM_P s){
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
	UiPrint_P(2,(u8)(UI_LOG_Y0+g_count),s);
	g_count++;
	WaitVsync(1);
}

void UiLogWait(void){
	UI_PRINT(2,UI_FOOTER_Y,"Press A");
	while(ReadJoypad(0)&BTN_A) WaitVsync(1);
	while(!(ReadJoypad(0)&BTN_A)) WaitVsync(1);
	while(ReadJoypad(0)&BTN_A) WaitVsync(1);
}
