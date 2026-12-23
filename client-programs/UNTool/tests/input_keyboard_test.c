#include <assert.h>
#include <stdio.h>
#include <string.h>
/* Include to feed the same per-port buffer used by the hardware callback. */
#include "../input_keyboard.c"
#include "../input_text.c"
static u16 pads[2];
static u8 frame, scenario;
static unsigned clears;
static char screen[24][86];
u16 ReadJoypad(u8 port){ return pads[port]; }
void UiClear(void){clears++;memset(screen,' ',sizeof(screen));}
void UiPrint(u8 x,u8 y,const char *s){
    if(y<24 && x<86){u8 col=x;for(const char* p=s;*p && col<86;p++)screen[y][col++]=*p;}
    if(y==5 && x==2 && scenario==6){
        assert(s[0]==((frame==2 || frame==3)?'s':'*'));
    }
    if(y==5 && x==2 && scenario==3){
        assert(strlen(s)==32);
        for(u8 i=0;i<32;i++) assert(s[i]=='*' || s[i]==' ' || s[i]=='_');
    }
}
void UiPrint_P(u8 x,u8 y,PGM_P s){UiPrint(x,y,s);}
void UiFrame_P(PGM_P title,u8 bottom){(void)bottom;UiPrint_P(3,1,title);}
void WaitVsync(int count){
    (void)count; assert(++frame<40);
    pads[0]=pads[1]=0;
    if(scenario==7){if(frame<4)pads[0]=BTN_B;}
    else if(scenario==6){
        if(frame==1 || frame==2) pads[1]=BTN_START; /* hold: only toggles once */
        if(frame==3) pending[0]=9;
        if(frame==4) pending[1]=13;
    }else if(scenario==1){
        if(frame==1){ pending[0]='a'; pads[1]=BTN_A; }
        if(frame==2) pending[1]='b';
        if(frame==3) pending[0]=8;
        if(frame==4) pending[1]=13;
    }else if(scenario==2){ pending[frame&1]=(frame<8)?'x':13; }
    else if((scenario==3 || scenario==5)){ pending[0]=27; }
    else if(scenario==4){ pending[frame&1]=(frame<=16)?'a':13; }
}
static void start(u8 n){ scenario=n; frame=0; pads[0]=pads[1]=0; }
int main(void){
    UiClear();draw_kbd(1,0,0,0);
    assert(screen[11][5]=='`' && screen[11][9]=='1');
    assert(screen[12][11]=='q' && screen[13][12]=='a' && screen[14][14]=='z');
    assert(!memcmp(screen[15]+30,"SPACE",5));
    draw_kbd(1,0,0,10);assert(screen[11][9]==' ');
    draw_kbd(1,0,0,0);assert(screen[11][9]=='1');
    draw_kbd(1,0,1,0);assert(screen[11][9]=='!' && screen[14][14]=='Z');
    UiClear();InputTextConsoleKeyboard(1,0,0,0);
    assert(screen[14][9]=='1' && screen[15][11]=='q' && screen[16][12]=='a' && screen[17][14]=='z');
    assert(InputTextKeyAt(2*INPUT_TEXT_KEYBOARD_COLS+11,0)==0);
    assert(InputTextKeyAt(3*INPUT_TEXT_KEYBOARD_COLS+10,0)==0);
    u8 cx=1,cy=0;
    for(u8 row=1;row<=3;row++){InputTextKeyboardMove(BTN_DOWN,&cx,&cy);assert(cx==0&&cy==row);}
    assert(InputTextKeyAt(cy*INPUT_TEXT_KEYBOARD_COLS+cx,0)=='z');
    assert(InputTextKeyAt(cy*INPUT_TEXT_KEYBOARD_COLS+cx,1)=='Z');
    InputTextKeyboardMove(BTN_DOWN,&cx,&cy);assert(cx==0&&cy==4);
    assert(InputTextKeyAt(cy*INPUT_TEXT_KEYBOARD_COLS+cx,0)==' ');
    InputTextKeyboardMove(BTN_RIGHT,&cx,&cy);assert(cx==0);
    InputTextKeyboardMove(BTN_UP,&cx,&cy);assert(cy==3&&cx==5);
    for(u8 n=0;n<20;n++)InputTextKeyboardMove(BTN_RIGHT,&cx,&cy);
    assert(cx==9);InputTextKeyboardMove(BTN_UP,&cx,&cy);assert(cy==2&&cx<11);
    InputKeyboardBegin();
    assert(InputKeyboardDecode(0,0x12)==0); /* left shift */
    assert(InputKeyboardDecode(0,0x1c)=='A');
    assert(InputKeyboardDecode(1,0x1c)=='a'); /* separate port */
    InputKeyboardDecode(0,0x59); /* both shifts */
    InputKeyboardDecode(0,0xf0); InputKeyboardDecode(0,0x12);
    assert(InputKeyboardDecode(0,0x16)=='!');
    InputKeyboardDecode(0,0xf0); InputKeyboardDecode(0,0x59);
    InputKeyboardDecode(0,0x58); InputKeyboardDecode(0,0x58);
    assert(InputKeyboardDecode(0,0x1c)=='A'); /* caps repeat no toggle */
    InputKeyboardDecode(0,0x12);
    assert(InputKeyboardDecode(0,0x1c)=='a'); /* shift inverts caps */
    InputKeyboardDecode(0,0xe0); assert(InputKeyboardDecode(0,0x75)==128);
    assert(InputKeyboardDecode(0,0x1c)=='a'); /* extended not sticky */
    InputKeyboardDecode(0,0xf0); assert(!InputKeyboardDecode(0,0x1c));
    InputKeyboardDecode(0,0xe1);
    for(u8 i=0;i<7;i++) assert(!InputKeyboardDecode(0,0x1c));
    assert(!InputKeyboardDecode(0,255));
    pads[0]=0xffff; pads[1]=BTN_A; assert(InputPad()==BTN_A);
    pads[1]=0xffff; assert(InputPad()==0);
    pads[0]=BTN_X; pads[1]=0; assert(InputPad()==BTN_X);
    /* A 1-frame BTN_B glitch must not latch; 2 consecutive frames latch. */
    pads[0]=BTN_B; pads[1]=0; InputPadFrame(); pads[0]=0; InputPadFrame();
    assert(InputPad()==0);
    pads[0]=BTN_B; InputPadFrame(); InputPadFrame(); pads[0]=0; InputPadFrame();
    assert(InputPad()==BTN_B); assert(InputPad()==0);
    pads[0]=pads[1]=0;
    pending[0]='1'; assert(InputMenu()==BTN_A); assert(InputMenu()==0);
    pending[1]='2'; assert(InputMenu()==BTN_B);
    pending[0]='3'; pending[1]='4'; assert(InputMenu()==(BTN_X|BTN_Y));
    pending[0]='5'; assert(InputMenu()==BTN_SELECT);
    pending[0]=128; pads[1]=BTN_B; assert(InputMenu()==(BTN_UP|BTN_B));
    pads[1]=0; pending[0]=13; assert(InputMenu()==BTN_A);
    pending[0]=27; assert(InputMenu()==BTN_B);
    InputKeyboardEnd(); assert(InputMenu()==0); assert(enabled);
    char text[65]="";
    unsigned previous_clears=clears;start(1); assert(InputText(text,sizeof(text),0)); assert(!strcmp(text,"a1"));assert(clears==previous_clears+1);
    start(2); text[0]=0; assert(InputText(text,4,0)); assert(!strcmp(text,"xxx"));
    memset(text,'z',64);text[64]=0;
    start(3); assert(!InputText(text,sizeof(text),1)); assert(strlen(text)==64);
    start(5); assert(!InputText(text,sizeof(text),0));
    strcpy(text,"secret"); start(6); assert(InputText(text,sizeof(text),1));
    assert(!strcmp(text,"secret"));
    start(3); assert(!InputText(text,sizeof(text),1)); /* next field hidden again */
    assert(InputKeyboardDecode(1,0x0d)==9);
    strcpy(text,"secret");start(3);
    assert(!InputWifiPassword(text,sizeof(text),"Omega AP \"2.4G\""));
    assert(!memcmp(screen[3]+4,"AP: Omega AP \"2.4G\"",19));
    for(u8 n=0;n<6;n++)assert(screen[5][2+n]=='*');
    const char* done="(Y) / [Enter] Done";
    assert(!memcmp(screen[UI_FOOTER_Y]+2,done,strlen(done)));
    unsigned done_hints=0;
    for(u8 row=0;row<24;row++)for(u8 col=0;col+4<=86;col++)
        if(!memcmp(screen[row]+col,"Done",4))done_hints++;
    assert(done_hints==1);

    UiClear();draw_kbd(0,0,0,0);assert(screen[11][4]=='['&&screen[11][6]==']');
    char code[25]; start(4); assert(InputInviteCode(code));
    assert(!strcmp(code,"UZEN-AAAA-AAAA-AAAA-AAAA"));
    text[0]=0;start(7);assert(!InputText(text,sizeof(text),0));assert(frame>=4&&!InputPad());
    /* Every printable ASCII character is available using pad + case toggle. */
    for(u8 ch=32;ch<127;ch++){
        u8 found=0;
        for(u8 i=0;i<INPUT_TEXT_KEYBOARD_ROWS*INPUT_TEXT_KEYBOARD_COLS;i++) if(InputTextKeyAt(i,0)==ch || InputTextKeyAt(i,1)==ch) found=1;
        assert(found);
    }
    /* SNES mouse signature (0x8000) on P2 permanently locks out P2 even if a
     * later mis-clocked read drops bit 15 and reports phantom BTN_B (0x0001). */
    pads[0]=0; pads[1]=0x8000; assert(InputHeld()==0);
    pads[1]=BTN_B; InputPadFrame(); InputPadFrame();
    assert(InputHeld()==0 && InputPad()==0);
    pads[0]=BTN_A; assert(InputPad()==BTN_A);
    pads[0]=pads[1]=0;
    puts("PASS: dual-port typing, modifiers, mixed joypad input, masking, long fields, limits, invitation entry and virtual key coverage");
}
