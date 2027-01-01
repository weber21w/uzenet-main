volatile u8 mk_paused,mk_pause_choice;
static void PauseRows(u8 bank){
    u8 *p=walk_scanrows,shift=shake_shown=ShakeRows();u16 a=0;
    /* A shake moves the arena down and repeats its top line; HUD rows stay. */
    for(u8 y=0;y<128;y++){*p++=bank;*p++=a>>8;*p++=a;if(y>=15&&shift)shift--;else a+=80;}
    *p++=0;*p++=0;*p=0;
}
/* Guard the actual transaction after row construction and audio service.
 * The entry-time blanking check cannot protect a later write. */
static void PauseWrite(u16 address,u8 bytes){
    AudioService();AudioBusWait(bytes);
    SpiRamWriteFrom(63,address,row,bytes);
}
static void PauseDraw(void){
    /* Every fight palette reserves0=red,1=white,15=black. */
    for(u8 y=0;y<64;y++){
        while(!TimeForRow())AudioService();
        Read(MK_PAUSE_ROWS+(u16)y*16,row+64,16);
        for(u8 x=0;x<128;x+=2){
            u8 packed=0;
            for(u8 k=0;k<2;k++){
                u8 xx=x+k,on=row[64+xx/8]&(128>>(xx&7));
                u8 selected=y>=19+mk_pause_choice*13&&y<31+mk_pause_choice*13;
                if(xx>=6&&xx<=10&&y>=22+mk_pause_choice*13&&y<=26+mk_pause_choice*13)on=1;
                packed=(packed<<4)|(on?!selected:15);
            }
            row[x/2]=packed;
        }
        PauseWrite((u16)(y+32)*80+8,64);
    }
}
#if !MK_NETWORK
/* Return 0=resume, 1=character select, 2=title. No simulation runs here. */
static u8 Pause(void){
    mk_capture_input=0;
    mk_paused=1;mk_pause_choice=0;AudioEffect(6);
    for(u8 y=0;y<128;y++){
        while(!TimeForRow())AudioService();
        Read(((SpiAddress)walk_front<<16)+(u16)y*80,row,80);
        PauseWrite((u16)y*80,80);
    }
    PauseDraw();while(sync_phase!=0)AudioService();PauseRows(63);
    u16 last=ReadJoypad(0)|ReadJoypad(1);u8 result=0;
    for(;;){
        __asm__ __volatile__(".global mk_pause_ready\nmk_pause_ready:" ::: "memory");
        AudioWaitField();
        if(!mk_game_mode&&(ReadJoypad(1)&BTN_START)){mk_game_mode=1;challenger_pending=1;result=3;break;}
        u16 keys=ReadJoypad(0)|ReadJoypad(1),edge=keys&~last;last=keys;
        if(edge&(BTN_START|BTN_B)){AudioEffect(5);break;}
        if(edge&BTN_A){result=mk_pause_choice;AudioEffect(4);break;}
        u8 old=mk_pause_choice;
        if(edge&BTN_UP)mk_pause_choice=(mk_pause_choice+2)%3;
        if(edge&BTN_DOWN)mk_pause_choice=(mk_pause_choice+1)%3;
        if(old!=mk_pause_choice){AudioEffect(3);PauseDraw();}
    }
    while(sync_phase!=0)AudioService();PauseRows(walk_front);mk_paused=0;
    previous2[0]=previous[0]=CombatKeys(0);previous2[1]=previous[1]=CombatKeys(1);
    return result;
}
#endif
