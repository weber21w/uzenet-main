#include "input_text.h"
#include "ui_log.h"
#include <string.h>
#include <stdio.h>

static const char kKeys[] PROGMEM =
	"1234567890-="
	"qwertyuiop[]"
	"asdfghjkl;,'"
	"zxcvbnm./ _"
	"@:#$%&()+*~";

static void draw_field(char* dst,u8 hidden){
	char b[40];
	if(hidden){
		u8 n=strlen(dst);
		if(n>32) n=32;
		for(u8 i=0;i<n;i++) b[i]='*';
		b[n]=0;
	}else{
		sprintf_P(b,PSTR("%-32s"),dst);
	}
	UiPrint(2,5,b);
}

static char key_at(u8 idx,u8 upper){
	char ch=(idx<sizeof(kKeys)-1)?(char)pgm_read_byte(&kKeys[idx]):' ';
	if(upper && ch>='a' && ch<='z') ch=(char)(ch-'a'+'A');
	return ch;
}

static void draw_kbd(u8 cx,u8 cy,u8 upper){
	UI_PRINT(2,8,"A=add B=del X=sp Y=done Sel=case");
	for(u8 r=0;r<5;r++){
		for(u8 c=0;c<12;c++){
			u8 idx=r*12+c;
			char ch=key_at(idx,upper);
			char s[2]={ch,0};
			UiPrint(2+c*2,11+r,s);
		}
	}
	UI_PRINT(1,11+cy,">");
	UI_PRINT(26,11+cy,"<");
	UI_PRINT(2+cx*2,17,"^");
}

u8 InputText(char* dst,u8 maxlen,u8 hidden){
	u8 len=strlen(dst);
	u8 cx=0;
	u8 cy=0;
	u8 upper=0;
	u16 prev=ReadJoypad(0);
	while(1){
		UiClear();
		if(hidden) UI_PRINT(2,2,"Edit Password");
		else UI_PRINT(2,2,"Edit Text");
		draw_field(dst,hidden);
		draw_kbd(cx,cy,upper);
		u16 j=ReadJoypad(0);
		u16 p=prev;
		prev=j;
		if((j&BTN_LEFT)&&!(p&BTN_LEFT)){ if(cx) cx--; }
		if((j&BTN_RIGHT)&&!(p&BTN_RIGHT)){ if(cx<11) cx++; }
		if((j&BTN_UP)&&!(p&BTN_UP)){ if(cy) cy--; }
		if((j&BTN_DOWN)&&!(p&BTN_DOWN)){ if(cy<4) cy++; }
		if((j&BTN_SELECT)&&!(p&BTN_SELECT)) upper^=1u;
		if((j&BTN_Y)&&!(p&BTN_Y)) return 1;
		if((j&BTN_B)&&!(p&BTN_B)){
			if(len) dst[--len]=0;
			else return 0;
		}
		if((j&BTN_X)&&!(p&BTN_X)){
			if(len<maxlen-1){ dst[len++]=' '; dst[len]=0; }
		}
		if((j&BTN_A)&&!(p&BTN_A)){
			u8 idx=cy*12+cx;
			if(idx<sizeof(kKeys)-1 && len<maxlen-1){
				dst[len++]=key_at(idx,upper);
				dst[len]=0;
			}
		}
		WaitVsync(1);
	}
}

u8 InputInviteCode(char code[25]){
	static const char chars[] PROGMEM="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
	char raw[17];
	u8 len=0,cx=0,cy=0;
	u16 prev=ReadJoypad(0);
	memset(raw,0,sizeof(raw));
	while(1){
		char shown[25];
		u8 out=0;
		shown[out++]='U'; shown[out++]='Z'; shown[out++]='E'; shown[out++]='N'; shown[out++]='-';
		for(u8 i=0;i<16;i++){
			if(i && !(i&3u)) shown[out++]='-';
			shown[out++]=(i<len)?raw[i]:'_';
		}
		shown[out]=0;
		UiClear();
		UI_PRINT(2,2,"UzeNet Invitation Code");
		UiPrint(2,5,shown);
		UI_PRINT(2,8,"A=add B=del Start=enroll Y=cancel");
		for(u8 r=0;r<4;r++){
			char row[17];
			for(u8 c=0;c<8;c++){
				row[c*2]=(char)pgm_read_byte(chars+r*8+c);
				row[c*2+1]=' ';
			}
			row[16]=0; UiPrint(4,(u8)(11+r),row);
		}
		UI_PRINT((u8)(4+cx*2),(u8)(15+cy),"^");
		u16 j=ReadJoypad(0), old=prev; prev=j;
		if((j&BTN_LEFT)&&!(old&BTN_LEFT)){ cx=cx?(u8)(cx-1u):7u; }
		if((j&BTN_RIGHT)&&!(old&BTN_RIGHT)){ cx=(u8)((cx+1u)&7u); }
		if((j&BTN_UP)&&!(old&BTN_UP)){ cy=cy?(u8)(cy-1u):3u; }
		if((j&BTN_DOWN)&&!(old&BTN_DOWN)){ cy=(u8)((cy+1u)&3u); }
		if((j&BTN_A)&&!(old&BTN_A) && len<16u){
			raw[len++]=(char)pgm_read_byte(chars+cy*8u+cx); raw[len]=0;
		}
		if((j&BTN_B)&&!(old&BTN_B) && len){ raw[--len]=0; }
		if((j&BTN_Y)&&!(old&BTN_Y)) return 0u;
		if((j&BTN_START)&&!(old&BTN_START) && len==16u){
			out=0; code[out++]='U'; code[out++]='Z'; code[out++]='E'; code[out++]='N';
			for(u8 i=0;i<16u;i++){
				if(!(i&3u)) code[out++]='-';
				code[out++]=raw[i];
			}
			code[out]=0; return 1u;
		}
		WaitVsync(1);
	}
}
