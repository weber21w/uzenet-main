/* MKJOY's button vectors and ground process sleeps. Ordinary buttons and
 * MOVES special_xfer have separate gates: ground animations do not set
 * PM_SPECIAL just because their ordinary button vector is disabled. */
static u8 GroundFacing(u8 i){return !NativeOtherRight(i);}
SIZE_TUNED("no-gcse") static void NativeGroundBegin(u8 i,u8 state){
    if(state<=3||state==8)NativeStop(i);
    u8 old=mk_stance[i],buttons=mk_button_mode[i];
    if(state!=8&&state!=9)attack_facing[i]=GroundFacing(i);
    mk_movement_tick[i]=attack_facing[i]|((state==9&&old==3)?2:0);
    mk_stance[i]=state;mk_movement_step[i]=mk_movement_done[i]=mk_jump_height[i]=0;
    mk_button_mode[i]=state==9?buttons:0;
}
static void NativeDuckHold(u8 i){
    mk_stance[i]=1;mk_movement_step[i]=6;mk_movement_done[i]=2;mk_button_mode[i]=2;
}
static void NativeGroundEntry(u8 i,u16 keys){
    mk_button_mode[i]=1;
    if(keys&BTN_DOWN){
        if(PsxHeight(i)<=81)NativeDuckHold(i);
        else NativeGroundBegin(i,1);
    }else if(attack_facing[i]!=GroundFacing(i))NativeGroundBegin(i,8);
}
static void NativeGroundControl(u8 i,u16 keys){
    u8 state=mk_stance[i],done=mk_movement_done[i];
    if(state){
        if(state==8||state==9){
            u16 p=NativeGroundFrame(i,state,mk_movement_step[i]);
            attack_facing[i]=(mk_movement_tick[i]&1)^!!(p&0x8000);
        }
        if(!done)return; /* mframew/backwards_ani still sleeping. */
        if(done==1){
            if(state==9){
                if(mk_movement_tick[i]&2)NativeGroundBegin(i,3);
                else NativeDuckHold(i);
            }else if(state==7)NativeDuckHold(i);
            else if(state>=5){
                NativeIdleEnter(i);NativeGroundEntry(i,keys);
            }else{
                mk_movement_done[i]=2;
                if(state==1)mk_button_mode[i]=2;
            }
            return; /* First loop sleep after a completed transition. */
        }
        if(state==1){
            if(attack_facing[i]!=GroundFacing(i)){NativeGroundBegin(i,9);return;}
            if(keys&BTN_X){NativeGroundBegin(i,3);return;}
            if(!(keys&BTN_DOWN))NativeGroundBegin(i,5);
        }else if(state==2){
            if(keys&BTN_DOWN){NativeGroundBegin(i,1);return;}
            if(attack_facing[i]!=GroundFacing(i)){NativeGroundBegin(i,8);return;}
            if(!(keys&BTN_X))NativeGroundBegin(i,6);
        }else if(state==3){
            if(attack_facing[i]!=GroundFacing(i)){NativeGroundBegin(i,9);return;}
            if(!(keys&BTN_DOWN)){NativeGroundBegin(i,5);return;}
            if(!(keys&BTN_X))NativeGroundBegin(i,7);
        }
        return;
    }
    /* JOY_ENTRY checks a retained low posture before entering stance. */
    if((mk_button_mode[i]&64)||oldmotion[i]==255){NativeGroundEntry(i,keys);return;}
    u8 walking=oldmotion[i]==1||oldmotion[i]==2;
    /* WALKWAKE checks held Run before angle_scan, facing and release. */
    if(oldmotion[i]==2&&(keys&MK_KEY_RUN)){
        if(mk_stamina[i])return;
        mk_run_delay[i]=PSX_STAMINA_DELAY;
    }
    u16 horizontal=keys&(BTN_RIGHT|BTN_LEFT);
    if((walking||mk_running[i])&&(keys&BTN_UP)&&horizontal){NativeJumpStart(i,keys);return;}
    if(mk_running[i])return; /* JOY_RUN does not turn/duck during the run. */
    if(attack_facing[i]!=GroundFacing(i)){NativeGroundBegin(i,8);return;}
    if(walking){
        u16 held=((oldmotion[i]==2)^attack_facing[i])?BTN_RIGHT:BTN_LEFT;
        if(!(keys&held)){WalkAdvance(i);NativeIdleEnter(i);mk_movement_done[i]=3;return;}
    }
    if(keys&BTN_X){NativeGroundBegin(i,2);return;}
    if(horizontal)return; /* Right/Left precede Up/Down in JOY_STANCE_LOOP. */
    if(keys&BTN_UP){NativeJumpStart(i,keys);return;}
    if(keys&BTN_DOWN)NativeGroundBegin(i,1);
}
SIZE_TUNED("no-ssa-phiopt,no-expensive-optimizations") static u8 NativeInputMode(u8 i){
    u8 pending=react_pending[i];
    if((react_edge[i]&4)&&(!pending||pending==178||pending==142))return (react_edge[i]&8)<<4;
    if(pending)return 128;
    if(CpuRapidOwns(i))return 128; /* drone_rfp calls init_special, even for LP/HP. */
    /* PC_ROBO_AIR accepts the LP free_xfer while ordinary buttons remain
       disabled. A pending hit still supersedes that switch process. */
    if(PsxRoboGrab(i)&&(mk_prop_ready[i]&64))return 0;
    u8 mode=(mk_native_jump[i]||mk_stance[i]==4)?3:(mk_button_mode[i]&3),locked=0;
    if(mk_reaction[i]){
        mode=0;locked=!(react_rule[i].getup&&mk_react_age[i]>=react_rule[i].getup);
    }else{
        u8 action=mk_action[i];
        /* Ordinary air_strike, like standing punches, never init_special. */
        if(action){mode=0;locked=(u8)(action-ACT_AIR_PUNCH)>1&&(action!=1||mk_strike_kind[i]>=2)&&!ThrowGetup(i);}
    }
    return mode|(locked?128:0);
}
