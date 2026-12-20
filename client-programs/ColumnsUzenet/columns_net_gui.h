/* This ROM trades the CPU player for networking, like AmoeNet. */
static const int8_t network_font[] PROGMEM="ABCDEFGHIJKLMNOPQRSTUVWXYZ>!";
static void NetworkScreen(const char *message) {
    FillVram(RAM_TILES_COUNT);
    rtl_RamifyFontEx(0,network_font,charlist,compfont,0,0x37,false);
    rtl_Print(8,6,PSTR("COLUMNS UZENET"));
    rtl_Print(4,12,message);
    rtl_Print(4,22,PSTR("SELECT TO CANCEL"));
}
static void ColumnsNetworkErrorScreen(void) {
    NetworkScreen(PSTR("CONNECTION LOST"));
    ColumnsNetworkClose();
    while(!(ReadJoypad(0)&(BTN_SELECT|BTN_START))) WaitVsync(1);
    game_state=GS_TITLE;
}
static void DoUzenetMenu(void) {
    NetworkScreen(PSTR("CONNECTING"));
    ColumnsNetworkBegin();
    u8 shown=255;
    while(ColumnsNetworkPhase()!=CN_PLAY) {
        ColumnsNetworkPoll();
        if(ReadJoypad(0)&BTN_SELECT) { ColumnsNetworkClose(); return; }
        u8 phase=ColumnsNetworkPhase();
        if(phase==CN_ERROR) { ColumnsNetworkErrorScreen();return; }
        if(phase==CN_ROOM) {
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
            ColumnsNetworkLoaded();
        } else if(shown!=phase) {
            NetworkScreen(phase==CN_MATCH?PSTR("WAITING FOR PLAYER"):PSTR("CONNECTING"));
            shown=phase;
        }
        WaitVsync(1);
    }
    /* Both peers use the same left/right seat ordering. */
    NetworkScreen(ColumnsNetworkSeat()?PSTR("YOU ARE RIGHT PLAYER"):PSTR("YOU ARE LEFT PLAYER"));
    WaitVsync(90);
    ramtilestate[0]=ramtilestate[1]=NEEDALLRAMMED;
}
void DoTitle(void) {
    game_state=GS_TITLE;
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
