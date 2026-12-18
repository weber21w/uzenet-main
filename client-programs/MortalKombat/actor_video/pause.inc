volatile u8 mk_paused,mk_pause_choice;
static void PauseRows(u8 bank){
    u8 *p=walk_scanrows,end=0,run=0,offset=0,camera=0,rate=0;u16 a=0;
#if MK_SFA_BACKGROUND
    /* Consume the direct-row bitmap sequentially instead of rebuilding a
     * variable shift and bank/index address for every scanout row. */
    const u8 *direct=bank==63?0:direct_rows[bank-61];
    u8 direct_bits=0;
#endif
    if(bank!=63){camera=buffer_camera[bank-61];run=pgm_read_byte(&mk_world_run_offsets[buffer_stage[bank-61]]);}
    for(u8 y=0;y<128;y++){
        u8 source_bank=bank;
        if(bank==63)a=(u16)y*80;
        else{
            if(y>=end){
                end=pgm_read_byte(&mk_world_runs[run].end);
                u16 info=pgm_read_word(&mk_world_runs[run++].info);
                rate=(info>>8)==1?info&15:(info>>4)&15;
                u8 retained=rate>4?4:rate;
                offset=RetainedOffset(camera,retained);
            }
            a=(u16)y*128+((y>=2&&y<=9)?0:offset);
#if MK_SFA_BACKGROUND
            if(!(y&7))direct_bits=*direct++;
            if(direct_bits&1){u32 source=DirectAddress(y,rate);source_bank=source>>16;a=source;}
            direct_bits>>=1;
#endif
        }
        *p++=source_bank;*p++=a>>8;*p++=a;
    }
    *p++=0;*p++=0;*p=0;
}
static void PauseDraw(void){
    const u8 white=1; /* Fixed combat palette: RGB332 white 255, black 0. */
    for(u8 y=0;y<64;y++){
        while(!TimeForRow()){WaitAudioField();}
        u8 mask;AudioRead(MK_PAUSE_CACHE+y,&mask,1);
        AudioRead(MK_PAUSE_CACHE+64+(u16)mask*16,row+64,16);
        for(u8 x=0;x<128;x+=2){
            u8 packed=0;
            for(u8 k=0;k<2;k++){
                u8 xx=x+k,on=row[64+xx/8]&(128>>(xx&7));
                u8 selected=y>=19+mk_pause_choice*13&&y<31+mk_pause_choice*13;
                if(xx>=6&&xx<=10&&y>=22+mk_pause_choice*13&&y<=26+mk_pause_choice*13)on=1;
                /* Palette 15 is black. Invert the selected row for contrast. */
                packed=(packed<<4)|((!!on^selected)?white:15);
            }
            row[x/2]=packed;
        }
        SpiRamWriteFrom(63,(u16)(y+32)*80+8,row,64);
    }
}
/* Return 0=resume, 1=character select, 2=title. No simulation runs here. */
static u8 Pause(void){
    mk_paused=1;mk_pause_choice=0;AudioEffect(6);
    for(u8 y=0;y<128;y++){
        while(!TimeForRow()){WaitAudioField();}
        ReadScene(y);
        SpiRamWriteFrom(63,(u16)y*80,row,80);
    }
    PauseDraw();while(sync_phase!=0);PauseRows(63);
    u16 last=ReadJoypad(0)|ReadJoypad(1);u8 result=0;
    __asm__ __volatile__(".global mk_pause_ready\nmk_pause_ready:" ::: "memory");
    for(;;){
        WaitAudioField();
        if(!mk_game_mode&&(ReadJoypad(1)&BTN_START)){mk_game_mode=1;challenger_pending=1;result=3;break;}
        u16 keys=ReadJoypad(0)|ReadJoypad(1),edge=keys&~last;last=keys;
        if(edge&(BTN_START|BTN_B)){AudioEffect(5);break;}
        if(edge&BTN_A){result=mk_pause_choice;AudioEffect(4);break;}
        u8 old=mk_pause_choice;
        if(edge&BTN_UP)mk_pause_choice=(mk_pause_choice+2)%3;
        if(edge&BTN_DOWN)mk_pause_choice=(mk_pause_choice+1)%3;
        if(old!=mk_pause_choice){AudioEffect(3);PauseDraw();}
    }
    while(sync_phase!=0);PauseRows(walk_front);mk_paused=0;
    previous[0]=CombatKeys(0);previous[1]=CombatKeys(1);
    return result;
}
