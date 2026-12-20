#include "input_keyboard.h"
#include "input_text.h"
#include "ui_log.h"
#include "flash_text.h"
#include <string.h>
#include <stdio.h>

/* Physical US QWERTY rows; zero padding is never selectable. */
static const char kKeys[INPUT_TEXT_KEYBOARD_ROWS][INPUT_TEXT_KEYBOARD_COLS+1] PROGMEM={
    "`1234567890-=", "qwertyuiop[]\\", "asdfghjkl;'", "zxcvbnm,./", " "
};
static const char kShift[INPUT_TEXT_KEYBOARD_ROWS][INPUT_TEXT_KEYBOARD_COLS+1] PROGMEM={
    "~!@#$%^&*()_+", "QWERTYUIOP{}|", "ASDFGHJKL:\"", "ZXCVBNM<>?", " "
};
static const u8 row_lengths[] PROGMEM={13,13,11,10,1};
/* The omitted Tab/Caps/Shift keys account for the larger left margins. */
static const u8 row_left[] PROGMEM={5,11,12,14,32};

static u8 finish(u8 result){
    InputKeyboardEnd();
    /* A dialog-closing press must not activate the screen underneath it. */
    while(InputPad()&(BTN_A|BTN_B|BTN_X|BTN_Y|BTN_START|BTN_SELECT))WaitVsync(1);
    return result;
}
static void draw_field(char* dst,u8 hidden,u8 blink,u8 capacity){
    char b[33];
    u8 n=strlen(dst), start=n>31?n-31:0;
    for(u8 i=0;i<32;i++)
        b[i]=(start+i<n)?(hidden?'*':dst[start+i]):' ';
    b[n-start]=blink<10?'_':' ';
    b[32]=0;UiPrint(2,5,b);
    snprintf_P(b,sizeof(b),PSTR("%u/%u chars  "),n,capacity);UiPrint(40,5,b);
}

static void key_selection(u8 cx,u8 cy,u8 top,u8 selected){
    u8 left=pgm_read_byte(row_left+cy)+cx*4;
    UiPrint_P(cy==4?18:left-1,top+cy,selected?PSTR("["):PSTR(" "));
    UiPrint_P(cy==4?46:left+1,top+cy,selected?PSTR("]"):PSTR(" "));
}

char InputTextKeyAt(u8 idx,u8 upper){
    u8 row=idx/INPUT_TEXT_KEYBOARD_COLS,col=idx%INPUT_TEXT_KEYBOARD_COLS;
    if(row>=INPUT_TEXT_KEYBOARD_ROWS || col>=pgm_read_byte(row_lengths+row)) return 0;
    char ch=upper==1?pgm_read_byte(&kShift[row][col]):pgm_read_byte(&kKeys[row][col]);
    if(upper==INPUT_TEXT_CAPS && ch>='a' && ch<='z') ch-=32;
    return ch;
}

void InputTextKeyboardMove(u16 pressed,u8* cx,u8* cy){
    if((pressed&BTN_LEFT) && *cx) --*cx;
    if((pressed&BTN_RIGHT) && *cx+1<pgm_read_byte(row_lengths+*cy)) ++*cx;
    u8 next=*cy;
    if((pressed&BTN_UP) && next) --next;
    if((pressed&BTN_DOWN) && next+1<INPUT_TEXT_KEYBOARD_ROWS) ++next;
    if(next!=*cy){
        u8 x=pgm_read_byte(row_left+*cy)+*cx*4;
        u8 left=pgm_read_byte(row_left+next),count=pgm_read_byte(row_lengths+next);
        *cx=x>left?(x-left+2)/4:0;
        if(*cx>=count) *cx=count-1;
        *cy=next;
    }
}

static void draw_keyboard(u8 cx,u8 cy,u8 upper,u8 blink,u8 top){
    for(u8 row=0;row<4;row++){
        u8 left=pgm_read_byte(row_left+row),count=pgm_read_byte(row_lengths+row);
        for(u8 col=0;col<count;col++){
            /* " k " also wipes an old selection bracket: no clear first,
             * which flickered when a redraw crossed a frame. */
            char cell[4]={' ',InputTextKeyAt(row*INPUT_TEXT_KEYBOARD_COLS+col,upper),' ',0};
            if(row==cy && col==cx && blink>=10) cell[1]=' ';
            UiPrint(left+col*4-1,top+row,cell);
        }
    }
    UiPrint_P(18,top+4,cy==4 && blink>=10?PSTR("                             "):PSTR("            SPACE            "));
    key_selection(cx,cy,top,1);
    static const char modes[] PROGMEM="     \0SHIFT\0CAPS ";
    UiPrint_P(64,top,FlashText(modes,upper,2));
}

static void draw_kbd(u8 cx,u8 cy,u8 upper,u8 blink){
    UI_PRINT(2,8,"(A) Add  (B) Delete  (X) Space  (Select) Shift");
    draw_keyboard(cx,cy,upper,blink,11);
}

static u8 prompt(char* dst,u8 maxlen,u8 hidden,PGM_P title,const char* ssid){
	if(!maxlen) return 0;
	u8 len=strlen(dst);
	if(len>=maxlen) return 0;
	InputKeyboardBegin();
	u8 cx=1;
	u8 cy=0;
	u8 upper=0,blink=0,reveal=0;
    u16 prev=InputPad();
    UiClear();UiFrame_P(title,21);
    if(ssid){UI_PRINT(4,3,"AP: ");if(ssid[0])UiPrint(8,3,ssid);else UI_PRINT(8,3,"(not selected)");}
    UI_PRINT(1,4,"+--------------------------------+");
    UI_PRINT(1,5,"|                                |");
    UI_PRINT(1,6,"+--------------------------------+");
    draw_kbd(cx,cy,upper,0);
    UI_PRINT(2,UI_FOOTER_Y,"(Y) / [Enter] Done   (B) Delete / Back   [Esc] Cancel");
    u8 shown_len=255,shown_reveal=255,shown_blink=255;
    while(1){
        if(len!=shown_len || reveal!=shown_reveal || blink/10!=shown_blink){
            draw_field(dst,hidden && !reveal,blink,maxlen-1);
            if(hidden)UiPrint_P(2,7,reveal?PSTR("(Start)[Tab] HIDE password"):PSTR("(Start)[Tab] SHOW password"));
            shown_len=len;shown_reveal=reveal;shown_blink=blink/10;
        }
        u8 old_cx=cx,old_cy=cy,old_upper=upper;
        for(u8 port=0;port<2;port++){
            u8 key=InputKeyboardGet(port);
            if(key==8 || key>=32)shown_len=255;
            if(key==13) return finish(1);
            if(key==27) return finish(0);
            if(hidden && key==9) reveal^=1;
            if(key==8){ if(len) dst[--len]=0; }
            else if(key>=32 && key<=126 && len<maxlen-1){
                dst[len++]=key; dst[len]=0;
            }
        }
		u16 j=InputPad();
		u16 p=prev;
		prev=j;
        if(j&~p&(BTN_A|BTN_B|BTN_X))shown_len=255;
        if(hidden && (j&BTN_START) && !(p&BTN_START)) reveal^=1;
        InputTextKeyboardMove(j&~p,&cx,&cy);
		if((j&BTN_SELECT)&&!(p&BTN_SELECT)) upper^=1u;
		if((j&BTN_Y)&&!(p&BTN_Y)) return finish(1);
		if((j&BTN_B)&&!(p&BTN_B)){
			if(len) dst[--len]=0;
			else return finish(0);
		}
		if((j&BTN_X)&&!(p&BTN_X)){
			if(len<maxlen-1){ dst[len++]=' '; dst[len]=0; }
		}
		if((j&BTN_A)&&!(p&BTN_A)){
			u8 idx=cy*INPUT_TEXT_KEYBOARD_COLS+cx;
			if(len<maxlen-1){
				dst[len++]=InputTextKeyAt(idx,upper);
				dst[len]=0;
			}
		}
        if(cx!=old_cx || cy!=old_cy || upper!=old_upper){
            key_selection(old_cx,old_cy,11,0);
            if(upper!=old_upper)draw_keyboard(cx,cy,upper,0,11);
            else key_selection(cx,cy,11,1);
        }
        blink=(j&~p&(BTN_LEFT|BTN_RIGHT|BTN_UP|BTN_DOWN|BTN_SELECT))?0:(blink+1)%20;
		WaitVsync(1);
	}
}

u8 InputTextPrompt(char* dst,u8 maxlen,u8 hidden,PGM_P title){
    return prompt(dst,maxlen,hidden,title,0);
}
u8 InputWifiPassword(char* dst,u8 maxlen,const char* ssid){
    return prompt(dst,maxlen,1,PSTR("WiFi password"),ssid);
}
u8 InputText(char* dst,u8 maxlen,u8 hidden){
    return InputTextPrompt(dst,maxlen,hidden,hidden?PSTR("Edit Password"):PSTR("Edit Text"));
}

u8 InputInviteCode(char code[25]){
	static const char chars[] PROGMEM="ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
	char raw[17];
	u8 len=0,cx=0,cy=2,blink=0;
	u16 prev=InputPad();
	memset(raw,0,sizeof(raw));
	InputKeyboardBegin();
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
		UI_PRINT(2,8,"(A)add (B)del (Start)enroll (Y)cancel");
		UI_PRINT(2,20,"Type code; [Enter]done [Esc]back");
        draw_keyboard(cx,cy,INPUT_TEXT_CAPS,blink,11);
        UI_PRINT(2,18,"Code uses A-H, J-N, P-Z and 2-9");
        u8 enter=0;
        for(u8 port=0;port<2;port++){
            u8 key=InputKeyboardGet(port);
            if(key==27) return finish(0);
            if(key==13) enter=1;
            if(key==8){ if(len) raw[--len]=0; }
            if(key>='a' && key<='z') key-=32;
            if(key && len<16u){
                for(u8 i=0;i<32;i++) if(key==pgm_read_byte(chars+i)){
                    raw[len++]=key; raw[len]=0; break;
                }
            }
        }
		u16 j=InputPad(), old=prev; prev=j;
        InputTextKeyboardMove(j&~old,&cx,&cy);
        if((j&BTN_A)&&!(old&BTN_A) && len<16u){
            u8 key=InputTextKeyAt(cy*INPUT_TEXT_KEYBOARD_COLS+cx,INPUT_TEXT_CAPS);
            for(u8 i=0;i<32;i++) if(key==pgm_read_byte(chars+i)){
                raw[len++]=key; raw[len]=0; break;
            }
        }
		if((j&BTN_B)&&!(old&BTN_B) && len){ raw[--len]=0; }
		if((j&BTN_Y)&&!(old&BTN_Y)) return finish(0);
		if((enter || ((j&BTN_START)&&!(old&BTN_START))) && len==16u){
			out=0; code[out++]='U'; code[out++]='Z'; code[out++]='E'; code[out++]='N';
			for(u8 i=0;i<16u;i++){
				if(!(i&3u)) code[out++]='-';
				code[out++]=raw[i];
			}
			code[out]=0; return finish(1);
		}
        blink=(j&~old&(BTN_LEFT|BTN_RIGHT|BTN_UP|BTN_DOWN))?0:(blink+1)%20;
		WaitVsync(1);
	}
}

void InputTextConsoleKeyboard(u8 cx,u8 cy,u8 upper,u8 blink){
    draw_keyboard(cx,cy,upper,blink,14);
}
