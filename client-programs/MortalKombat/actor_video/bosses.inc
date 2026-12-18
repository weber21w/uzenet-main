static void BossLeave(void){
    for(u8 i=0;i<2;i++)if(mk_roster[i]>=7){mk_fighter[i]=mk_roster[i];mk_roster[i]=mk_morph[i]=0;}
}
static void BossEnter(void){
    for(u8 i=0;i<2;i++){
        mk_roster[i]=mk_fighter[i];mk_morph[i]=0;boss_motion[i]=255;boss_tick[i]=0;
        if(mk_fighter[i]>=7)mk_fighter[i]=mk_fighter[i]==7?1:mk_fighter[i]==8?0:6;
    }
}
static void BossControls(void){
    for(u8 i=0;i<2;i++){
        if(mk_roster[i]==8&&mk_damage[i]>=100){mk_morph[i]=0;mk_fighter[i]=0;}
        if(boss_motion[i]!=mk_motion[i]){boss_motion[i]=mk_motion[i];boss_tick[i]=0;}
        else if(boss_tick[i]<240)boss_tick[i]++;
        if(mk_roster[i]==8&&CanControl(i)&&!mk_action[i]){
            u16 raw=ReadJoypad(i);
#if MK_NET
            if(mk_net_active)raw=mk_net_keys[i];
#endif
            if((raw&(BTN_SL|BTN_SR))==(BTN_SL|BTN_SR)&&!(previous[i]&BTN_X)){
                if(raw&BTN_UP){mk_morph[i]=0;mk_fighter[i]=0;}
                else {mk_fighter[i]=mk_morph[i]?(mk_fighter[i]+1)%7:0;mk_morph[i]=1;}
                mk_movement_step[i]=mk_movement_done[i]=0;AudioEffect(4);
            }
        }
    }
}
static u8 __attribute__((noinline)) BossPose(u8 i,MkCombatPose *p){
    if(!NativeBoss(i))return 0;
    u8 a=mk_action[i],seq=0;
    if(mk_damage[i]>=100)seq=7;
    else if(mk_round_state==2||mk_round_state==6)seq=8;
    else if(a==ACT_FALL)seq=7;
    else if(a==3||a==ACT_FROZEN||a==ACT_SPEARED||mk_round_state==5&&i!=mk_round_winner)seq=6;
    else if(a==ACT_SHOT)seq=5;
    else if(a==ACT_THROW)seq=9;
    else if(a==ACT_EXTRA&&mk_roster[i]==7)seq=4;
    else if(mk_stance[i]==4)seq=4;
    else if(a)seq=a==2||a==ACT_SWEEP||a==ACT_LOW?3:2;
    else if(mk_motion[i]==1||mk_motion[i]==2)seq=1;
    u8 boss=mk_roster[i]-7,n=pgm_read_byte(&mk_boss_lengths[boss][seq]);
    u8 frame=seq==5||(!boss&&a&&seq!=6&&seq!=7)?(mk_action_tick[i]?mk_action_tick[i]-1:0):seq<2||seq==8?(seq&&(boss||seq==8)?ClockField()/6:ClockField())%n:(u16)boss_tick[i]*n/(seq==7?48:32);
    if(seq==5&&boss&&frame>=108)frame=67+(frame-108)%41;
    if(seq==7&&mk_damage[i]>=100&&mk_round_state>=2)frame=n-1;
    if(frame>=n)frame=n-1;
    u8 id;TableRead(MK_BOSS_SEQUENCES,768UL,pgm_read_word(&mk_boss_offsets[boss][seq])+frame,&id,1);
    TableRead(MK_BOSS_DIRECTORY,256*8UL,(u16)id*sizeof(*p),p,sizeof(*p));return 1;
}
static u8 BossActionPose(u8 i){
    if((mk_roster[i]!=7&&mk_roster[i]!=8)||mk_morph[i])return 0;
    u8 a=mk_action[i];
    if(a!=1&&a!=2&&a!=ACT_THROW&&a!=ACT_SHOT&&a!=ACT_EXTRA)return 0;
    if(a==ACT_SHOT&&mk_action_tick[i]>=(mk_roster[i]==8?26+41*mk_boss_burst[i]:60)){mk_action[i]=0;oldmotion[i]=255;return 0;}
    mk_motion[i]=16+a;flip[i]=attack_facing[i];
    pose[i]=IdlePose(mk_fighter[i],0);
    if(++mk_action_tick[i]>=(a==ACT_SHOT?255:a==ACT_THROW?(mk_hit_latched[i]?180:32):a==ACT_EXTRA?63:a==1?38:29)){
        mk_action[i]=mk_jump_height[i]=0;oldmotion[i]=255;
    }
    return 1;
}
