/* Menu and simulation integration for the CPU-free UART-v4 build. */
static void NetworkMessage(const char *message) {
    ClearVram(); DrawMapRLE(3,3,map_title);
    Print(7,16,message); Print(7,22,PSTR("SELECT TO CANCEL"));
}
static void NetworkFailure(void) {
    MT_NetworkClose(); StopSong();
    NetworkMessage(PSTR("CONNECTION ERROR"));
    while(ReadJoypad(0)) WaitVsync(1);
    while(!(ReadJoypad(0)&(BTN_START|BTN_SELECT|BTN_A))) WaitVsync(1);
}
static u16 NetworkHash(void) {
    /* Every field byte is initialized before play, including configuration and
     * color surfaces. No pointers, wall-clock timers or audio state are hashed. */
    const u8 *p=(const u8*)fields;
    u16 hash=networkGarbageRng;
    for(u16 i=0;i<sizeof(fields);i++) {
        hash^=(u16)p[i]<<8;
        for(u8 b=0;b<8;b++) hash=(hash&0x8000u)?(hash<<1)^0x1021u:hash<<1;
    }
    return hash;
}
static void NetworkPrepare(void) {
    cpuMode=false; vsMode=true; networkMode=true;
    memset(fields,0,sizeof(fields));
    for(u8 i=0;i<2;i++) {
        fields[i].useGhostBlock=true;
        fields[i].dasDelay=DAS_DEFAULT; fields[i].aprDelay=APR_DEFAULT;
    }
    /* Match rules do not inherit either console's local options. */
    P1Level=P2Level=20;
    networkGarbageRng=(u16)(MT_NetworkSeed()>>16)^0xace1u;
    networkButtons[0]=networkButtons[1]=0;
    DrawMapRLE(0,0,map_main); initFields();
    MT_NetplayBeginMatch(&networkPlay);
    MT_NetplayRecordStateHash(&networkPlay,0,NetworkHash());
    Print(15,3,networkPlay.role==1?PSTR("YOU P1"):PSTR("YOU P2"));
    StartSongNo(songNo);
}
static void NetworkMatch(void) {
    /* Restore local preferences after leaving online play. */
    u8 savedLevel[2]={P1Level,P2Level};
    u8 savedDas[2]={fields[0].dasDelay,fields[1].dasDelay};
    u8 savedApr[2]={fields[0].aprDelay,fields[1].aprDelay};
    bool savedGhost[2]={fields[0].useGhostBlock,fields[1].useGhostBlock};
    NetworkMessage(PSTR("CONNECTING")); MT_NetworkBegin();
    u8 shown=255; bool finished=false, result=false;
    while(MT_NetworkPhase()!=MT_NET_PLAY) {
        MT_NetworkPoll(&networkPlay);
        if(ReadJoypad(0)&BTN_SELECT) goto leave;
        u8 phase=MT_NetworkPhase();
        if(phase==MT_NET_ERROR) goto error;
        if(phase==MT_NET_ROOM) { NetworkPrepare(); MT_NetworkLoaded(); }
        else if(phase!=shown && phase!=MT_NET_FENCE) {
            NetworkMessage(phase==MT_NET_MATCH?PSTR("WAITING FOR PLAYER"):PSTR("CONNECTING"));
        }
        shown=phase; MT_NetworkWaitVsync(&networkPlay,1);
    }
    for(;;) {
        MT_NetworkWaitVsync(&networkPlay,1);
        u16 joy=ReadJoypad(0);
        if((joy&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT)) goto leave;
        if(MT_NetworkPhase()==MT_NET_ERROR) {
            if(result) goto leave;
            goto error;
        }
        if(finished) {
            if(!networkPlay.hash_waiting && !networkPlay.pending_hash_valid && MT_NetworkDrained()) {
                if(!result) {
                    StopSong(); StartSong(song_ending);
                    Print(2,15,fields[0].gameOver?strYouLose:strYouWin);
                    Print(28,15,fields[1].gameOver?strYouLose:strYouWin);
                    if(fields[0].gameOver && fields[1].gameOver) {
                        Print(2,15,PSTR("DRAW     ")); Print(28,15,PSTR("DRAW     "));
                    }
                    Print(14,19,PSTR("START: MENU")); result=true;
                    networkPlay.state=MT_NETPLAY_STATE_RUNNING;
                }
                if(joy&BTN_START) goto leave;
            }
            if(!result) {
                networkPlay.state=MT_NETPLAY_STATE_STALLED;
                MT_NetplayDisplayTick(&networkPlay);
            }
            continue;
        }
        /* START stays local (quit chord only); SELECT remains the hold button. */
        MT_NetplayCaptureLocalInput(&networkPlay,joy&~BTN_START);
        MT_NetworkPoll(&networkPlay);
        if(MT_NetplayTakeFrame(&networkPlay,&networkButtons[0],&networkButtons[1])) {
            for(f=0;f<2;f++) { runStateMachine(); processAnimations((u8)f); }
            finished=fields[0].gameOver || fields[1].gameOver;
            if(finished || networkPlay.simulation_frame%MT_NETPLAY_HASH_INTERVAL==0)
                MT_NetplayRecordStateHash(&networkPlay,networkPlay.simulation_frame,NetworkHash());
            if(finished) Print(14,19,PSTR("CHECKING..."));
        }
        MT_NetplayDisplayTick(&networkPlay);
    }
error:
    NetworkFailure();
leave:
    MT_NetworkClose(); StopSong(); networkMode=false;
    P1Level=savedLevel[0]; P2Level=savedLevel[1];
    for(u8 i=0;i<2;i++) {
        fields[i].dasDelay=savedDas[i]; fields[i].aprDelay=savedApr[i];
        fields[i].useGhostBlock=savedGhost[i];
    }
    while(ReadJoypad(0)) WaitVsync(1);
}
static void NetworkMain(void) {
    InitMusicPlayer(patches); SetFontTable(fonts); SetTileTable((const char*)tetrisTiles);
    for(u8 i=0;i<2;i++) {
        fields[i].useGhostBlock=true;
        fields[i].dasDelay=DAS_DEFAULT; fields[i].aprDelay=APR_DEFAULT;
    }
    u8 option=0;
    for(;;) {
        ClearVram(); DrawMapRLE(3,3,map_title);
        Print(15,15,strMenu1PGame); Print(15,16,strMenu2PGame);
        Print(15,17,strMenuUzenet); Print(15,18,strMenuOptions);
        Print(15,19,strMenuVsCpuGame);
        Print(12,22,strCopyright); Print(7,23,strLicence);
        SetTile(14,15+option,CURSOR_TILE);
        u16 previous=0, joy;
        for(;;) {
            WaitVsync(1); joy=ReadJoypad(0); u16 down=joy&~previous; previous=joy;
            if(down&(BTN_UP|BTN_DOWN|BTN_SELECT)) {
                SetTile(14,15+option,0);
                option=(option+((down&BTN_UP)?4:1))%5;
                SetTile(14,15+option,CURSOR_TILE); PlayFx(1,0x90,true);
            }
            if(down&(BTN_START|BTN_A)) break;
        }
        srand(GetVsyncCounter());
        while(ReadJoypad(0)) WaitVsync(1);
        if(option==2) NetworkMatch();
        else if(option==3) OptionsMenu();
        else { cpuMode=option==4; vsMode=option!=0; game(); }
        while(ReadJoypad(0)) WaitVsync(1);
    }
}
