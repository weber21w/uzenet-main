/* GPL-3.0-or-later. Decisions follow captured native CPU behaviour.
 * Produces physical SNES input edges, through the same rules as a human. */
static u8 cpu_tick,cpu_random=73,cpu_plan,cpu_guard,cpu_flurry,cpu_grab;
static u8 cpu_finish_tick;
static u8 cpu_special_cooldown;
static u8 cpu_wait,cpu_morph;
static void __attribute__((noinline)) CpuStep(void){
    mk_cpu_keys=0;
    if(cpu_special_cooldown)cpu_special_cooldown--;
    if(mk_round_state!=5)cpu_finish_tick=0;
    if(mk_game_mode||!CanControl(1)){cpu_plan=cpu_guard=cpu_flurry=cpu_grab=cpu_wait=0;return;}
    /* Native Shang Tsung (native-boss-cpu-shang.json): 200-700 fields as a
       fighter, then 76-86 in his own form. Every fourth visit he casts and
       changes straight afterwards; otherwise he backs away first. */
    if(mk_roster[1]==8){
        if(cpu_morph){if(mk_game_ticks&1)cpu_morph--;}
        else if(!mk_action[1]&&!mk_stance[1]){
            cpu_random=cpu_random*17+43;
            mk_morph[1]^=1;mk_fighter[1]=mk_morph[1]?cpu_random%7:0;
            mk_movement_step[1]=mk_movement_done[1]=cpu_plan=0;AudioEffect(4);
            if(mk_morph[1])cpu_morph=100+(cpu_random>>1)+(cpu_random&63);
            else if(cpu_random&48)cpu_morph=39;
            else{StartAction(1,ACT_SHOT);return;}
        }
    }
    if(mk_round_state==5){
        cpu_plan=cpu_guard=0;
        if(mk_round_tick<45)return;
        s16 gap=(s16)mk_x[0]-mk_x[1];u16 toward=gap<0?BTN_LEFT:BTN_RIGHT,away=gap<0?BTN_RIGHT:BTN_LEFT;
        if(gap<0)gap=-gap;
        u8 f=mk_fighter[1],want=mk_stage==2?22:f==6?44:(f==3||f==5)?60:22;
        if(!cpu_finish_tick){if(gap>want+2){mk_cpu_keys=toward;return;}if(gap<want-2){mk_cpu_keys=away;return;}}
        if(mk_stage==2){mk_cpu_keys=BTN_DOWN|BTN_Y;return;}
        static const u8 commands[7][8] PROGMEM={
            {1,0,1,0,1,5,255},{3,0,3,0,3,6,255},{1,2,1,5,255},
            {1,0,1,3,0,3,7,255},{1,3,0,3,0,3,5,255},{1,2,3,4,1,255},{4,0,4,255}};
        u8 step=cpu_finish_tick/8,command=pgm_read_byte(&commands[f][step]);
        if(command==255){cpu_finish_tick=0;return;}
        if((cpu_finish_tick++&7)>=4)return;
        if(command<=4)mk_cpu_keys=BTN_SL|(command==1?toward:command==2?BTN_DOWN:command==3?away:command==4?BTN_UP:0);
        else mk_cpu_keys=command==5?BTN_Y:command==6?BTN_B:BTN_SL;
        return;
    }
    if(cpu_guard){cpu_guard--;mk_cpu_keys=BTN_SL;return;}
    u16 toward=mk_x[1]>mk_x[0]?BTN_LEFT:BTN_RIGHT,away=toward==BTN_LEFT?BTN_RIGHT:BTN_LEFT;
    u8 distance=Gap();
    /* A crouching player stays a low target while reacting to a hit. */
    u8 low=(mk_stance[0]&1)||(CombatKeys(0)&BTN_DOWN);
    if((mk_roster[1]==7||mk_roster[1]==8)&&!mk_morph[1]){
        if(mk_roster[1]==8){if(!mk_action[1])mk_cpu_keys=away;return;}
        /* Native Goro (native-boss-cpu-goro.json) walks to 77 source pixels,
           picks one attack, then backs off for 28 fields and stands: longer
           after a hit than a block. A leap that lands on its target repeats. */
        if(mk_action[1]){cpu_plan=mk_action[1];return;}
        cpu_random=cpu_random*17+43;u8 roll=cpu_random>>4,action=0;
        if(cpu_plan){
            if(cpu_plan==ACT_EXTRA&&distance<=7)action=ACT_EXTRA;
            else if(cpu_plan==3)cpu_wait=0;
            else if(cpu_plan==ACT_THROW)cpu_wait=14;
            else if(cpu_plan!=ACT_SHOT){cpu_wait=mk_action[0]?(cpu_plan==2?107:75):cpu_plan==2&&roll<8?8:64;cpu_special_cooldown=28;}
            cpu_tick=roll<4?2+(cpu_random&15):0;cpu_plan=0;
        }
        if(action);
        else if(cpu_wait){cpu_wait--;if(cpu_special_cooldown)mk_cpu_keys=away;return;}
        else if(distance>38){
            mk_cpu_keys=toward;
            if(distance<60||!cpu_tick||--cpu_tick||mk_projectile[1])return;
            action=ACT_SHOT;
        }else if(mk_action[0]==ACT_FALL)return;
        else if(low)action=roll<10?ACT_THROW:ACT_EXTRA;
        else action=roll<6?ACT_EXTRA:roll<10?2:roll<13?1:ACT_THROW;
        mk_cpu_keys=0;StartAction(1,action);
        return;
    }
    if(cpu_plan){
        u8 f=mk_fighter[1],step=(6-cpu_plan)/2;cpu_plan--;
        if(f==1)mk_cpu_keys=BTN_SL|(step<2?away:toward);
        else if(f==3)mk_cpu_keys=step==0?BTN_Y:away|(step==2?BTN_B:0);
        else if(step==0)mk_cpu_keys=(f==2||f==4)?BTN_DOWN:f==5?toward:away;
        else if(step==2)mk_cpu_keys=(f==6?away:toward)|BTN_B;
        return;
    }
    /* Native ordinary fighters (native-regular-cpu.json, 630 fights): walk to
       54 source pixels and attack at once. They never jump. The ladder
       position does not change them; easy and hard are this port's own. */
    cpu_random=cpu_random*17+43;
    u8 roll=cpu_random>>4;
    if(cpu_flurry){
        if(mk_action[1]>1)cpu_flurry=0;
        else if(!mk_action[1]||mk_action_tick[1]==5){
            mk_cpu_keys=BTN_B;
            if(!--cpu_flurry&&!cpu_grab&&roll<4)cpu_guard=30;
        }
        return;
    }
    if(mk_action[1]||mk_stance[1]==4)return;
    if(cpu_grab){
        cpu_grab=0;
        if(distance<=28&&!mk_throw_owner&&(!mk_action[0]||mk_action[0]==3)&&!mk_jump_height[0]&&!NativeBoss(0)){ThrowStart(1);mk_hit_latched[1]=1;return;}
    }
    if(cpu_wait){cpu_wait--;return;}
    u8 a=mk_action[0];
    if(a&&a!=3&&a!=ACT_FALL&&a<=ACT_EXTRA&&mk_action_tick[0]==1&&distance>27&&distance<=52){
        if(roll<4*mk_difficulty){cpu_guard=21+roll;mk_cpu_keys=BTN_SL;return;}
        if(roll>=8){mk_cpu_keys=distance<43?BTN_DOWN|BTN_A:away|BTN_A;return;}
    }
    if(distance>27){
        mk_cpu_keys=toward;
        if(distance>30&&!low&&cpu_random<2)cpu_plan=6;
        return;
    }
    cpu_wait=!mk_difficulty?32:(cpu_random&7)==1?40:0;
    if(low){
        if(roll<10){mk_cpu_keys=BTN_DOWN|BTN_A;return;}
        cpu_flurry=cpu_grab=1;
    }else if(roll<7){cpu_flurry=(cpu_random&12)?5+((cpu_random>>2)&3):2;}
    else mk_cpu_keys=roll<10?BTN_A:roll<12?BTN_X:away|(roll<14?BTN_X:BTN_A);
}
