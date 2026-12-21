/* Eight-fighter frontend; uses the existing MK SPI loader, scanout and audio. */
#include "front_assets.h"
volatile u8 mk_front_state=1,mk_select_reveal,mk_continue_count;
volatile u16 mk_front_tick,mk_front_presentations;
static u8 challenger_pending;
static const u8 port_roster[MK_FIGHTERS] PROGMEM={1,2,3,5,6,4,7,8};
SIZE_TUNED("no-tree-forwprop") static void FrontShow(void){
    u8 title=mk_front_state==1;
    Read(title?MK_TITLE_PALETTE:0,walk_palette,16);
    for(u8 y=0;y<128;y++){
        AudioBusWait(256);walk_busy=1;Read((title?MK_TITLE_PIXELS:256)+(u16)y*80,row,80);
        if(!title){
            for(u8 i=0;i<2;i++){
                if(i&&!mk_game_mode)continue;
                u8 n=PsxOwnSlot(i),top=27+i*2;
                if(y>=43&&y<106){
                    u8 *p=row+i*60;Read(MK_SELECT_PREVIEWS+(u16)n*1260+(u16)(y-43)*20,p,20);
                    /* One preview each: turn player two's to face player one,
                       down to the name below it. */
                    if(i&&y<97)for(u8 *q=p+19;p<q;){
                        u8 a=*p,b=*q;*p++=(b<<4)|(b>>4);*q--=(a<<4)|(a>>4);
                    }
                }
                if(n>=4){n-=4;top+=33;}
                u8 *p=row+20+n*10+i,w=9-i*2,ink=(i+1)*17,bottom=top+31-i*4;
                if(y==top||y==bottom)memset(p,ink,w+1);
                else if(y>top&&y<bottom)p[0]=p[w]=ink;
            }
            if(y==40)memset(row+(mk_front_state==3?68:4),0x33,6);
            if(y==118)memset(row+(mk_game_mode?43:22),0x44,mk_game_mode?16:9);
        }
        SpiRamWriteFrom(61,(u16)y*80,row,80);walk_busy=0;
        if(!(y&7))AudioService();
    }
    u8 *p=walk_scanrows;
    while(sync_phase!=0);walk_busy=1;
    for(u8 y=0;y<128;y++){u16 a=(u16)y*80;*p++=61;*p++=a>>8;*p++=a;}
    *p++=0;*p++=0;*p=0;walk_busy=0;
    walk_ready=1;SetRenderingParameters(FIRST_RENDER_LINE,WALK_HEIGHT);mk_front_presentations++;
    /* Publishing the screen can wait a whole field after the last row's
       refill. Refill now before the title/selection loop waits for vsync. */
    AudioService();
}
static void FrontEnd(void){
    challenger_pending=0;
#if MK_NETWORK
again:
    if(mk_net_failed){NetworkClose();mk_front_state=1;}
#endif
    /* Initial IDs, selection and CPU picks all come from this fixed roster. */
    if(mk_front_state==1){
        AudioMusic(MK_TITLE_MUSIC);FrontShow();
        u16 held=ReadJoypad(0)|ReadJoypad(1);
        __asm__ __volatile__(".global mk_title_ready\nmk_title_ready:" ::: "memory");
        for(;;){
            WaitVsync(1);AudioService();mk_front_tick++;
            u16 keys=ReadJoypad(0)|ReadJoypad(1),edge=keys&~held;held=keys;
            if(edge&BTN_START)break;
        }
#if MK_NETWORK
        /* The title stays up while the ESP finds a peer; B cancels. */
        if(!NetworkMatch())goto again;
#endif
    }
    if(mk_front_state!=3)mk_front_state=2;
    AudioMusic(MK_SELECT_MUSIC);FrontShow();
#if MK_NETWORK
    /* Both consoles select from the agreed pads: player one, then two. */
    u16 last[2]={65535,65535};
#else
    u16 last[2]={ReadJoypad(0),ReadJoypad(1)};
#endif
    __asm__ __volatile__(".global mk_front_ready\nmk_front_ready:" ::: "memory");
    while(mk_front_state<4){
#if MK_NETWORK
        if(!NetworkExchange(ReadJoypad(0)&4095))goto again;
        mk_front_tick++;
        u8 player=mk_front_state==3?1:0;
        u16 keys=mk_net_keys[player],edge=keys&~last[player];last[player]=keys;
#else
        WaitVsync(1);AudioService();mk_front_tick++;
        u8 player=mk_front_state==3?1:0;
        u16 keys=ReadJoypad(player)|(player?ReadJoypad(0):0),edge=keys&~last[player];last[player]=keys;
#endif
        u8 changed=0;
#if !MK_NETWORK
        if(edge&BTN_SELECT){mk_game_mode^=1;if(!mk_game_mode){mk_front_state=2;last[0]=ReadJoypad(0);}changed=1;}
#endif
        if(edge&(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT)){
            /* Four above four; left and right run through both rows. */
            u8 n=PsxOwnSlot(player);
            if(edge&BTN_LEFT)n--;
            else if(edge&BTN_RIGHT)n++;
            else n^=4;
            n&=7;
            mk_fighter[player]=pgm_read_byte(port_roster+n);AudioEffect(3);changed=1;
        }
        if(edge&BTN_B){mk_front_state=2;changed=1;}
        if(edge&(BTN_A|BTN_START)){
            AudioEffect(FighterSfx(mk_fighter[player],MK_NAME_SFX_BASE));
            if(!player&&mk_game_mode){mk_front_state=3;last[1]=MK_NETWORK?65535:ReadJoypad(0)|ReadJoypad(1);changed=1;}
            else {mk_front_state=4;break;}
        }
        if(changed)FrontShow();
    }
}
static void ShowBattlePlan(void){
    if(mk_game_mode)return;
    u8 n=(PsxOwnSlot(0)+1+(mk_front_tick&3))&7;
    mk_fighter[1]=pgm_read_byte(port_roster+n);
}
static void BuildVersus(void){}
static void ShowVersus(void){}
static u8 ContinueScreen(void){return 0;}
