/* Local CPU and online modes share storage, never execution. */
static void NetworkPrintRam(u8 y,const u8 *text) {
    u8 col=0;
    while(*text && y<=18u) {
        u8 c=*text++;
        if(c=='\n') { y++; col=0; continue; }
        if(c<' ' || c>'Z') c=' ';
        if(col<26u) PrintChar(7+col++,y,c);
    }
}
static void NetworkMessage(const char *message) {
    ClearVram(); DrawMapRLE(3,3,map_title);
    if(message) Print(7,16,message);
    Print(7,22,PSTR("SELECT TO CANCEL"));
}
static void NetworkFailure(void) {
    u8 sub=0,err=MT_NetworkError(&sub);
    MT_NetworkClose(); StopSong();
    const u8 *txt=MT_NetworkStatusText();
    if(txt) {
        NetworkMessage(0);
        NetworkPrintRam(16,txt);
    } else {
        NetworkMessage(PSTR("LINK ERROR"));
        PrintChar(7,18,'E'); PrintChar(8,18,(u8)('0'+err)); PrintHexByte(10,18,sub);
    }
    while(ReadJoypad(0)) WaitVsync(1);
    while(!(ReadJoypad(0)&(BTN_START|BTN_SELECT|BTN_A))) WaitVsync(1);
}
u16 MT_GameHash(u8 player) {
    /* Every field byte is initialized before play, including configuration and
     * color surfaces. No pointers, wall-clock timers or audio state are hashed. */
    const u8 *p=(const u8*)&fields[player];
    u16 hash=networkGarbageRng[player];
    for(u16 i=0;i<sizeof(fields[0]);i++) {
        u8 x=(u8)(hash>>8)^p[i];
        x^=x>>4;
        hash=(hash<<8)^((u16)x<<12)^((u16)x<<5)^x;
    }
    return hash;
}
u8 MT_GameLost(u8 player) { return fields[player].gameOver; }
/* Share this owner/replay adapter to avoid duplicate AVR code. */
__attribute__((noinline)) u8 MT_GameStep(u8 player,u16 buttons,u8 credit) {
    f=player; networkButtons[player]=buttons; networkAttack=0;
    u16 pending=(u16)fields[player].garbageQueue+credit;
    fields[player].garbageQueue=pending>255u?255u:pending;
    runStateMachine(); processAnimations(player);
    return networkAttack;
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
    networkGarbageRng[0]=networkGarbageRng[1]=(u16)(MT_NetworkSeed()>>16)^0xace1u;
    networkButtons[0]=networkButtons[1]=0;
    DrawMapRLE(0,0,map_main); initFields();
    Print(15,3,networkPlay.role==1?PSTR("YOU P1"):PSTR("YOU P2"));
    StartSongNo(songNo);
}
static void NetworkMatch(void) {
    /* Restore local preferences after leaving online play. */
    u8 savedLevel[2]={P1Level,P2Level};
    u8 savedDas[2]={fields[0].dasDelay,fields[1].dasDelay};
    u8 savedApr[2]={fields[0].aprDelay,fields[1].aprDelay};
    bool savedGhost[2]={fields[0].useGhostBlock,fields[1].useGhostBlock};
    cpuMode=false;
reconnect:
    NetworkMessage(PSTR("CONNECTING")); MT_NetworkBegin();
    u8 shown=255, choice=0; bool result=false, released=false; u16 previous=0;
    while(MT_NetworkPhase()!=MT_NET_PLAY) {
        MT_NetworkPoll(&networkPlay);
        if(ReadJoypad(0)&BTN_SELECT) goto leave;
        u8 phase=MT_NetworkPhase();
        if(phase==MT_NET_ERROR) goto error;
        if(phase==MT_NET_ROOM) { NetworkPrepare(); MT_NetworkLoaded(); }
        else if(phase!=shown && phase<MT_NET_FENCE) {
            NetworkMessage(phase==MT_NET_MATCH?PSTR("WAITING FOR PLAYER"):PSTR("CONNECTING"));
        }
        shown=phase; MT_NetworkWaitVsync(&networkPlay,1);
    }
    for(;;) {
        MT_NetworkWaitVsync(&networkPlay,1);
        u16 joy=ReadJoypad(0);
        if((joy&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT)) goto leave;
        if(MT_NetworkPhase()==MT_NET_ERROR) {
            if(!result) goto error;
        }
        for(u8 replay=0;replay<4u;replay++) MT_NetworkRemote(&networkPlay);
        if(networkPlay.state>=MT_NETPLAY_STATE_TIMED_OUT) goto error;
        if(networkPlay.stopped) {
            if(result || (networkPlay.remote_final && networkPlay.final_sent && !networkPlay.stage_count && MT_NetworkDrained())) {
                if(!result) {
                    if(!fields[0].gameOver && !fields[1].gameOver) goto error;
                    StopSong(); StartSong(song_ending);
                    Print(2,15,fields[0].gameOver?strYouLose:strYouWin);
                    Print(28,15,fields[1].gameOver?strYouLose:strYouWin);
                    if(fields[0].gameOver && fields[1].gameOver) {
                        Print(2,15,PSTR("DRAW     ")); Print(28,15,PSTR("DRAW     "));
                    }
                    Print(15,19,PSTR("CONTINUE")); Print(15,20,PSTR("QUIT"));
                    SetTile(14,19,CURSOR_TILE); result=true;
                }
                /* A held hard-drop/rotate must not dismiss the result. Navigation
                 * and confirmation on the same frame only move the selection. */
                if(!joy) released=true;
                u16 down=released?(joy&~previous):0; previous=joy;
                if(down&(BTN_UP|BTN_DOWN)) {
                    SetTile(14,19+choice,0);choice^=1;SetTile(14,19+choice,CURSOR_TILE);
                } else if(down&(BTN_A|BTN_START)) {
                    if(choice) goto leave;
                    MT_NetworkClose(); StopSong();
                    while(ReadJoypad(0)) WaitVsync(1);
                    goto reconnect;
                }
            }
            if(!result) {
                MT_NetplayCaptureLocalInput(&networkPlay,0);
                MT_NetworkPoll(&networkPlay);
            }
            continue;
        }
        /* The local owner advances without waiting for remote input. A full
         * retained-send buffer applies bounded backpressure, never drops input. */
        MT_NetplayCaptureLocalInput(&networkPlay,joy&~BTN_START);
        MT_NetworkPoll(&networkPlay);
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
    InitMusicPlayer(patches); SetFontTable((const char*)fonts); SetTileTable((const char*)tetrisTiles);
    for(u8 i=0;i<2;i++) {
        fields[i].useGhostBlock=true;
        fields[i].dasDelay=DAS_DEFAULT; fields[i].aprDelay=APR_DEFAULT;
    }
    u8 option=0;
    for(;;) {
        ClearVram(); DrawMapRLE(3,3,map_title);
        Print(15,15,strMenu1PGame); Print(15,16,strMenu2PGame);
        Print(15,17,strMenuUzenet); Print(15,18,strMenuOptions);
        Print(15,19,strMenuVsCpuGame); PrintChar(22,19,(char)('0'+cpuSkill));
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
            if(option==4 && (down&(BTN_LEFT|BTN_RIGHT))) {
                if((down&BTN_LEFT) && cpuSkill>CPU_SKILL_MIN) cpuSkill--;
                if((down&BTN_RIGHT) && cpuSkill<CPU_SKILL_MAX) cpuSkill++;
                PrintChar(22,19,(char)('0'+cpuSkill));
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
