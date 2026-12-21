/* GPL-3.0-or-later. Decision cadence/distance policy adapted from SFA2 game.c.
 * Produces physical SNES input edges, through the same rules as a human. */
static u8 cpu_random=73; /* Survives loading, so matches do not repeat. */
/* MKDRONE randper columns 2/4/7 for the three menu difficulties, scaled to
 * 256: d_randpers (react at all), rpt_counter (strike back after a block),
 * rpt_counter_airborns (answer a jump-in). */
static const u8 cpu_odds[3][3] PROGMEM={{77,141,179},{141,179,205},{26,85,179}};
static u8 CpuRoll(u8 kind){
    u8 level=mk_difficulty;if(level>2)level=2;
    cpu_random=cpu_random*17+43+(u8)mk_game_ticks;
    return (u8)(cpu_random^(cpu_random>>4))<pgm_read_byte(&cpu_odds[kind][level]);
}
/* MKDRONE d_get_his_action/is_he_attacking: what the opponent is threatening.
 * A shot in flight outlives the pose which released it. */
static u8 CpuThreat(s16 distance){
    u8 a=mk_action[0];
    if(mk_projectile[0])return 64;
    if(mk_reaction[0]||a==ACT_FROZEN||a==ACT_THROWN)a=0;
    if(a==ACT_SHOT||a==ACT_RUSH)return a;
    if(distance>=60)return 0;
    if(a)return a;
    return mk_native_jump[0]&&distance<40?63:0;
}
SIZE_TUNED("no-thread-jumps") static void CpuStep(void){
    mk_cpu_keys=0;
    if(cpu_special_cooldown)cpu_special_cooldown--;
    if(mk_game_mode||!CanControl(1)){cpu_plan=cpu_guard=0;return;}
    /* Paired fatalities are disabled. Finish with the same native combat
       policy instead of replaying the unavailable MK1 finisher commands. */
    if(mk_round_state==5&&mk_round_tick<45){
        cpu_plan=cpu_guard=0;
        return;
    }
    u16 toward=mk_x[1]>mk_x[0]?BTN_LEFT:BTN_RIGHT,away=toward==BTN_LEFT?BTN_RIGHT:BTN_LEFT;
    s16 distance=(s16)mk_x[1]-mk_x[0];if(distance<0)distance=-distance;
    /* d_beware: one roll for each new action of the opponent. Then d_block/
       d_duck_block/d_block_projectile hold until the attack is over (at most
       0x80 fields) and d_post_block may answer with an uppercut. */
    u8 threat=CpuThreat(distance);
    /* d_beware runs from the drone's idle loops only: an action that starts
       while the CPU is busy is still new once it is free. */
    if(threat!=cpu_seen&&!mk_action[1]){
        cpu_seen=threat;
        if(threat==63){if(CpuRoll(2))cpu_plan=22;}
        else if(threat&&!cpu_guard&&CpuRoll(0)){cpu_guard=128;cpu_plan=0;}
    }
    if(cpu_guard){
        if(threat){
            cpu_guard--;mk_cpu_keys=BTN_SR;
            if(threat==ACT_SWEEP||threat==ACT_LOW)mk_cpu_keys|=BTN_DOWN;
            return;
        }
        cpu_guard=0;if(distance<=30&&CpuRoll(1))cpu_plan=22;
    }
    /* Cyrax's bomb: hold LK past get_tsl's 0x10, then forward forward + HK. */
    if(cpu_plan>=64){
        u8 n=--cpu_plan-64;if(!n)cpu_plan=0;
        mk_cpu_keys=BTN_A|(n<9&&(n>5||n<3)?toward:0)|(n<3?BTN_X:0);return;
    }
    if(cpu_plan>6){
        if(--cpu_plan==6)cpu_plan=0;
        mk_cpu_keys=BTN_DOWN|(cpu_plan&&cpu_plan<12?BTN_Y:0);return;
    }
    /* The native roster contains no bosses or morphs. */
    if(cpu_plan){
        /* Two specials per fighter, three steps of two fields each. Right
           means toward the opponent and Left away; Up stands for A and Start
           for the shoulder button R, so a step fits in the pad's low byte. */
#define CPU_A BTN_UP
#define CPU_R BTN_START
        static const u8 plans[MK_FIGHTERS][2][3] PROGMEM={
            {{BTN_DOWN,BTN_LEFT,BTN_LEFT|BTN_Y},{BTN_DOWN,BTN_LEFT,BTN_LEFT|BTN_Y}},   /* Kano */
            {{BTN_DOWN,0,BTN_RIGHT|BTN_B},{BTN_DOWN,0,BTN_RIGHT|BTN_B}},              /* Sub-Zero */
            {{BTN_DOWN,0,BTN_RIGHT|BTN_B},{BTN_DOWN,0,BTN_RIGHT|BTN_B}},              /* Sonya */
            {{BTN_LEFT,0,BTN_LEFT|CPU_A},{BTN_RIGHT,BTN_DOWN,BTN_DOWN|CPU_R}},        /* Cyrax: net, or teleport */
            {{BTN_RIGHT,0,BTN_RIGHT|BTN_Y},{BTN_RIGHT,0,BTN_RIGHT|BTN_Y}},            /* Liu Kang */
            {{BTN_RIGHT,0,BTN_RIGHT|BTN_B},{BTN_RIGHT,0,BTN_RIGHT|CPU_A}},            /* Sektor: rocket, or teleport */
            {{BTN_DOWN,BTN_LEFT,BTN_LEFT|BTN_B},{BTN_DOWN,BTN_LEFT,BTN_LEFT|BTN_Y}},   /* Stryker: low or high grenade */
            {{BTN_LEFT,0,BTN_LEFT|BTN_B},{BTN_RIGHT,0,BTN_RIGHT|CPU_A}},              /* Smoke: spear, or teleport */
        };
        u8 step=(6-cpu_plan)/2;cpu_plan--;
        u8 k=pgm_read_byte(&plans[mk_fighter[1]-1][!!(cpu_random&32)][step]);
        mk_cpu_keys=(k&(BTN_B|BTN_Y|BTN_DOWN))|(k&BTN_RIGHT?toward:0)|(k&BTN_LEFT?away:0)|(k&CPU_A?BTN_A:0)|(k&CPU_R?BTN_SR:0);
        return;
    }
    if(mk_action[1]||mk_stance[1]==4)return;
    if(distance>30)mk_cpu_keys=toward;
    u8 tick=++cpu_tick,mask=mk_difficulty==0?15:mk_difficulty==1?7:3;
    if(tick&mask)return;
    cpu_random=cpu_random*17+43;
    if(distance>48){
        if((cpu_random&16)&&!cpu_special_cooldown){cpu_plan=FighterHas(1,FT_BOMB)&&cpu_random&64?64+48:6;cpu_special_cooldown=120;}
        else if((cpu_random&7)==0)mk_cpu_keys|=BTN_UP;
        return;
    }
    if(distance>32)return;
    static const u16 buttons[4] PROGMEM={BTN_Y,BTN_B,BTN_X,BTN_A};
    mk_cpu_keys=pgm_read_word(&buttons[(cpu_random>>4)&3]);
    if((cpu_random&7)==0)mk_cpu_keys|=BTN_DOWN;
    else if((cpu_random&7)==1)mk_cpu_keys=away|BTN_X;
    else if((cpu_random&7)==2)mk_cpu_keys=away|BTN_A;
    else if(distance<=22&&(cpu_random&7)==3)mk_cpu_keys=toward|BTN_B;
}
