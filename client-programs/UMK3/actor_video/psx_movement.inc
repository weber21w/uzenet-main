static __attribute__((noinline)) u16 NativeJumpFrame(u8 i,u8 age){
    u8 kind=jump_dx[i]?1+(((u8)jump_dx[i]>>7)^attack_facing[i]):0;
    /* NativeJumpStart produces only40/even or39/odd flight lengths. */
    u8 group=PsxOwnSlot(i)*6+kind*2+(mk_jump_fields[i]&1);
    if(age>=PSX_JUMP_POSE_FIELDS)age=PSX_JUMP_POSE_FIELDS-1;
    u16 pose;Read(PSX_JUMP_POSES+((u16)group*PSX_JUMP_POSE_FIELDS+age)*2,&pose,2);
    return pose;
}
/* UMK3 flight through the reused fractional motion, collision and compositor.
 * The 40-field gravity-before-position path is generated offline. No PS1
 * scheduler, duplicate renderer or floating point is needed on AVR. */
SIZE_TUNED("no-expensive-optimizations") static void NativeJumpStart(u8 i,u16 keys){
    /* do_jump_up/do_flip group_sound(1); robot group is explicitly silent. */
    u8 voice=FighterByte(i,FIGHTER(run_sfx));
    if(voice!=MK_RUN_VOICE_BASE+MK_JUMP_SILENT_GROUP)AudioHit(voice+MK_JUMP_VOICE_BASE-MK_RUN_VOICE_BASE,i);
    native_jump_saved[i]=PsxPictureAt(i,1).faceid&0x7fff;
    /* Walking/Run angle_scan enters do_flip without face_opponent. */
    if(!(keys&(BTN_LEFT|BTN_RIGHT)))FaceOther(i);
    jump_dx[i]=(keys&BTN_RIGHT)?24:(keys&BTN_LEFT)?-24:0;
    if(jump_dx[i])NativeStop(i); /* do_flip, unlike do_jump_up, stops first. */
    NativeMove(i,jump_dx[i]<0?-PSX_ANGLE_VELOCITY:jump_dx[i]?PSX_ANGLE_VELOCITY:0);
    mk_native_jump[i]=1;mk_jump_fields[i]=mk_jump_fraction[i]>=624?39:40;mk_native_y[i]=0;mk_stance[i]=4;
    mk_movement_step[i]=mk_movement_tick[i]=mk_movement_done[i]=0;
}
static u8 NativeJumpInput(u8 i,u16 edge){
    if(!mk_native_jump[i])return 0;
    if(mk_action[i]&&!AirAttack(i)){mk_native_jump[i]=0;return 0;}
    u8 age=mk_movement_step[i];
    u8 end=mk_jump_fields[i];
    /* MKJOY angle_jump_call is a human-only callback; air_strike supersedes it.
     * Animation effects yield to occupied lanes, just like Run footsteps. */
    /* Pad0 is human in both modes; pad1 is human in versus mode. */
    if(!mk_action[i]&&i<=mk_game_mode
       &&(NativeJumpFrame(i,age)&0x8000)
       &&(age==end||!(edge&(BTN_A|BTN_SL|BTN_B|BTN_SR)))){
        __asm__ __volatile__(".global mk_flip_whoosh\nmk_flip_whoosh:" ::: "memory");
        AudioFootstep(MK_FLIP_WHOOSH_BASE+i);
    }
    if(age<end)return 1;
    if(age==end){AudioEffect(MK_FOOTSTEP_BASE+2);NativeStop(i);mk_jump_fraction[i]+=(u16)JumpFlight(end-1);}
    mk_native_y[i]=mk_jump_height[i]=mk_stance[i]=native_power[i]=mk_no_block[i]=mk_unthrowable[i]=0;
    if(AirAttack(i))mk_action[i]=0;
    if(age==end&&jump_dx[i])FaceOther(i);
    if(age>=end+(jump_dx[i]?3:6)||(edge&BTN_X)){NativeIdleEnter(i);mk_native_jump[i]=0;return 0;}
    /* allow_moves at landing: attack/block may interrupt, direction waits. */
    return 1;
}
static void NativeJumpPhysics(void){
    for(u8 i=0;i<2;i++)if(mk_native_jump[i]&&!(react_edge[i]&16)){
        u8 age=mk_movement_step[i]?mk_movement_step[i]-1:0;
        if(age<mk_jump_fields[i]){
            s32 y=JumpFlight(age);u16 fraction=y;
            mk_native_y[i]=(s8)(y>>16)+(mk_jump_fraction[i]>(u16)(65535-fraction));
        }else mk_native_y[i]=0;
        mk_jump_height[i]=mk_native_y[i]<0?-ProjectY(mk_native_y[i]):0;
    }
}
