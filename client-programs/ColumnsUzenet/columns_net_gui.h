/* This ROM trades the CPU player for networking, like AmoeNet. */
static const int8_t network_font[] PROGMEM="ABCDEFGHIJKLMNOPQRSTUVWXYZ>:?!";
static void NetworkLoadFont(void) {
    rtl_RamifyFontEx(0,network_font,charlist,compfont,0,0x37,false);
    /* Paint crisp '.' (tile 30), '-' (tile 31), and '_' (tile 32) in spare RAM tiles. */
    memset(ram_tiles+30u*64u,0,192u);
    ram_tiles[30u*64u+5u*8u+3u]=0x37;ram_tiles[30u*64u+5u*8u+4u]=0x37;
    ram_tiles[30u*64u+6u*8u+3u]=0x37;ram_tiles[30u*64u+6u*8u+4u]=0x37;
    for(u8 i=2u;i<6u;i++) ram_tiles[31u*64u+3u*8u+i]=0x37;
    for(u8 i=1u;i<7u;i++) ram_tiles[32u*64u+6u*8u+i]=0x37;
}
static void NetworkPrintRam(u8 y,const char *s) {
    for(u8 row=0u;row<2u && *s;row++) {
        u8 len=0u;
        while(s[len] && s[len]!='\n') len++;
        u8 x=len<VRAM_TILES_H?(u8)((VRAM_TILES_H-len)>>1):0u;
        for(u8 i=0u;i<len;i++) {
            u8 c=(u8)s[i];
            if(c>='a' && c<='z') c=(u8)(c-('a'-'A'));
            if(x<VRAM_TILES_H) {
                if(c>='0' && c<='9') rtl_SetVram(x,y,(u8)(RAM_TILES_COUNT+41u+(c-'0')));
                else if(c=='.') rtl_SetVram(x,y,30u);
                else if(c=='-') rtl_SetVram(x,y,31u);
                else if(c=='_') rtl_SetVram(x,y,32u);
                else if(c!=' ') {
                    u8 t=rtl_FindChar((int8_t)c,network_font);
                    if(t<RAM_TILES_COUNT) rtl_SetVram(x,y,t);
                }
            }
            x++;
        }
        s+=len;
        if(*s=='\n') s++;
        y=(u8)(y+2u);
    }
}
static void NetworkScreenBase(const char *footer) {
    FillVram(RAM_TILES_COUNT);
    NetworkLoadFont();
    rtl_Print(8,6,PSTR("COLUMNS UZENET"));
    if(footer) rtl_Print(4,22,footer);
}
static void NetworkScreen(const char *message) {
    NetworkScreenBase(PSTR("SELECT TO CANCEL"));
    rtl_Print(4,12,message);
}
static void NetworkScreenStatus(const char *ram_msg,const char *fallback_p,const char *footer) {
    NetworkScreenBase(footer);
    if(ram_msg && ram_msg[0]) NetworkPrintRam(12,ram_msg);
    else rtl_Print(4,12,fallback_p);
}
static void NetworkVersusScreen(const char *left_name,const char *right_name) {
    NetworkScreenBase((const char *)0);
    if(left_name[0]) NetworkPrintRam(10,left_name);
    else rtl_Print(10,10,PSTR("LEFT PLAYER"));
    rtl_Print(14,12,PSTR("VS"));
    if(right_name[0]) NetworkPrintRam(14,right_name);
    else rtl_Print(9,14,PSTR("RIGHT PLAYER"));
    rtl_Print(5,19,ColumnsNetworkSeat()?PSTR("YOU ARE RIGHT PLAYER"):PSTR("YOU ARE LEFT PLAYER"));
}
static void ColumnsNetworkErrorScreen(void) {
    NetworkScreenStatus(ColumnsNetworkStatusText(),PSTR("CONNECTION LOST"),PSTR("PRESS START OR SELECT"));
    ColumnsNetworkClose();
    while(ReadJoypad(0)&(BTN_SELECT|BTN_START)) WaitVsync(1);
    while(!(ReadJoypad(0)&(BTN_SELECT|BTN_START))) WaitVsync(1);
    game_state=GS_TITLE;
}
static void DoUzenetMenu(void) {
    char name0[17],name1[17];
    name0[0]=name1[0]=0;
    network_over=0;
    NetworkScreen(PSTR("CONNECTING"));
    ColumnsNetworkBegin();
    u8 shown=255,shown_rev=255;
    while(ColumnsNetworkPhase()!=CN_PLAY) {
        ColumnsNetworkPoll();
        if(ReadJoypad(0)&BTN_SELECT) { ColumnsNetworkClose(); return; }
        u8 phase=ColumnsNetworkPhase();
        if(phase==CN_ERROR) { ColumnsNetworkErrorScreen();return; }
        if(phase==CN_ROOM) {
            ColumnsNetworkFetchName(0u,name0,16u);
            ColumnsNetworkFetchName(1u,name1,16u);
            if(ColumnsNetworkPhase()==CN_ERROR) { ColumnsNetworkErrorScreen();return; }
            /* Title dwell, previous local games and peer arrival timing must
             * never affect a network match's RNG or gameplay state. */
            u32 seed=ColumnsNetworkSeed();
            lfsr[0]=lfsr[1]=(u16)seed; if(!lfsr[0]) lfsr[0]=lfsr[1]=0x2a46;
            lfsr[2]=(u16)(seed>>16); if(!lfsr[2]) lfsr[2]=0xace1;
            game_mode=1;cpustate=0;level=1;musictrack=1;
            memset(padstate,0,sizeof(padstate));memset(oldpadstate,0,sizeof(oldpadstate));
            memset(cursetype,0,sizeof(cursetype));memset(preview,0,sizeof(preview));
            memset(piece,0,sizeof(piece));
            flashcount=magiccolor=magiccolorwait=crashedredrawtime=cursorpos=winner=0;
            globalflashcounter=GLOBALFLASHCOUNT;pcm_priority=pcm_timeleft=0;
            SetInitialState();
            network_lost=network_done=0;
            state[0]=state[1]=0; /* Shared load barrier starts both wells. */
            NetworkVersusScreen(name0,name1);
            shown=CN_FENCE;
            ColumnsNetworkLoaded();
        } else if(phase!=CN_FAIL_STATUS && phase!=CN_FENCE) {
            u8 rev=ColumnsNetworkStatusRev();
            if(shown!=phase || shown_rev!=rev) {
                NetworkScreenStatus(ColumnsNetworkStatusText(),
                    phase==CN_MATCH?PSTR("WAITING FOR PLAYER"):PSTR("CONNECTING"),
                    PSTR("SELECT TO CANCEL"));
                shown=phase;shown_rev=rev;
            }
        }
        WaitVsync(1);
    }
    /* Both peers see the same left/right UzeNet names before the wells begin. */
    NetworkVersusScreen(name0,name1);
    WaitVsync(105);
    ramtilestate[0]=ramtilestate[1]=NEEDALLRAMMED;
}
void DoTitle(void) {
    game_state=GS_TITLE;
    network_over=0;
    u8 selection=0;
    NetworkScreen(PSTR("PRESS START"));FadeIn(2,false);
    while(ReadJoypad(0)) WaitVsync(1);
    u16 previous=0;
    for(;;) {
        u16 joy=ReadJoypad(0), down=joy&~previous;previous=joy;
        if(down&(BTN_UP|BTN_DOWN)) selection^=1u;
        FillVram(RAM_TILES_COUNT);
        rtl_Print(8,6,PSTR("COLUMNS UZENET"));
        rtl_Print(11,13,PSTR("VERSUS"));rtl_Print(11,16,PSTR("UZENET"));
        rtl_Print(9,selection?16:13,PSTR(">"));
        if(down&BTN_START) break;
        WaitVsync(1);
    }
    if(selection) DoUzenetMenu();
    else { game_mode=1;cpustate=0;game_state=INITIALSTATE; }
}
