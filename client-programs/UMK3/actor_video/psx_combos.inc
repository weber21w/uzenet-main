/* MKCOMBO process sleeps flattened into native SPI graph/pose programs. */
static void PsxComboLoad(u8 i,u8 node){
    mk_combo_node[i]=node;

}
static void PsxComboBegin(u8 i,u8 knee){
    mk_combo_pose[i]=PsxPictureAt(i,1).faceid^((u16)attack_facing[i]<<15);
    PsxComboLoad(i,psx_combo_roots[PsxOwnSlot(i)][knee]);
    mk_action[i]=ACT_COMBO;mk_action_tick[i]=1;mk_combo_phase[i]=1;
    mk_combo_buttons[i]=mk_combo_last[i]=mk_combo_outcome[i]=0;mk_punch_pending[i]=0;
}
static u8 PsxComboRequirement(u8 i,u8 requirement,u16 keys){
    u8 target=1-i;
    if(requirement==1)return BackHeld(i,keys);
    if(requirement==3)return !!(keys&(mk_x[i]>mk_x[target]?BTN_LEFT:BTN_RIGHT));
    if(requirement==4)return !!(keys&BTN_DOWN);
    if(requirement==6)return !!(keys&BTN_UP);
    if(requirement==7)return 0; /* cb_q_no: deliberately unreachable option. */
    if(requirement==8)mk_damage_scale[target]=2;
    if(requirement==5&&mk_combo_hits[target]>=3&&!mk_damage_scale[target])mk_damage_scale[target]=1;
    return 1;
}
static __attribute__((noinline)) void PsxComboInput(u8 i,u16 keys,u16 edge){
    u8 buttons=0;
    if(edge&BTN_A)buttons|=1;if(edge&BTN_SL)buttons|=2;if(edge&BTN_X)buttons|=4;
    if(edge&BTN_B)buttons|=8;if(edge&BTN_SR)buttons|=16;
    mk_combo_buttons[i]|=buttons;
    if(mk_combo_phase[i]!=1)return;
    u8 age=mk_action_tick[i];const PsxComboNode *rule=PsxComboAt(i,mk_combo_node[i]);
    if(i&&!mk_game_mode){
        if(age<MK_CPU_COMBO_SLEEP)return;
        if(CpuNativeDifficulty(mk_difficulty)<MK_CPU_COMBO_THRESHOLD){
            /* Return to do_elbow/do_knee after the drone's four sleeps. */
            mk_combo_phase[i]=4;mk_action[i]=mk_strike_kind[i]==9?2:1;
            if(mk_strike_kind[i]==8||!mk_skill_step[i]){
                mk_skill_step[i]=0;mk_action_tick[i]=PsxNormalRule(i)->end+1;
            }else mk_action_tick[i]=mk_skill_tick[i];
            return;
        }
        mk_combo_buttons[i]=mk_combo_outcome[i]=mk_hit_latched[i]=0;
        mk_combo_phase[i]=2;mk_action_tick[i]=0;
        if(!PsxAirborne(1-i)){react_edge[1-i]|=1;NativeStop(1-i);}
        __asm__ __volatile__(".global mk_combo_cpu_ground_checked\nmk_combo_cpu_ground_checked:" ::: "memory");
        return;
    }
    if(age>=rule->time+5){mk_combo_phase[i]=3;mk_action_tick[i]=0;return;}
    if(age<4||age>rule->time||!mk_combo_buttons[i])return;
    u8 count=0,mask=mk_combo_buttons[i]&~(1<<mk_combo_last[i]);
    for(;mask;mask>>=1)count+=mask&1;
    if(count>1)return;
    u8 node=mk_combo_node[i];
    do{
        const PsxComboNode *candidate=PsxComboAt(i,node);
        if((mk_combo_buttons[i]&(1<<candidate->button))&&PsxComboRequirement(i,candidate->requirement,keys)){
            mk_combo_node[i]=node;mk_combo_last[i]=candidate->button;
            mk_combo_buttons[i]=mk_combo_outcome[i]=mk_hit_latched[i]=0;
            mk_combo_phase[i]=2;mk_action_tick[i]=0;
            if(!PsxAirborne(1-i)){react_edge[1-i]|=1;NativeStop(1-i);}
            __asm__ __volatile__(".global mk_combo_human_ground_checked\nmk_combo_human_ground_checked:" ::: "memory");
            return;
        }
        node=candidate->alternate;
    }while(node!=255);
}
static void PsxComboMove(u8 i){
    if(mk_action[i]!=ACT_COMBO||mk_combo_phase[i]==1)return;
    u8 mode=mk_combo_phase[i]==3?2:mk_combo_outcome[i];
    const PsxComboNode *rule=PsxComboAt(i,mk_combo_node[i]);
    struct __attribute__((packed)){u16 pose;s8 dx;} step;
    Read(rule->frames[mode]+(u16)mk_action_tick[i]*3,&step,3);
    mk_combo_pose[i]=step.pose;
    if(step.dx)MoveForward(i,step.dx);
}
static void PsxComboContact(u8 i){
    if(mk_action[i]!=ACT_COMBO)return; /* Keep a simultaneous interrupt. */
    mk_stamina[i]=0;mk_run_delay[i]=40;
    u8 next=PsxComboAt(i,mk_combo_node[i])->next;
    if(next!=255){
        PsxComboLoad(i,next);mk_combo_phase[i]=1;mk_action_tick[i]=0;
    }else mk_combo_outcome[i]=1;
}
static void PsxComboFinish(u8 i){
    if(mk_action[i]!=ACT_COMBO||mk_combo_phase[i]==1)return;
    u8 mode=mk_combo_phase[i]==3?2:mk_combo_outcome[i];
    const PsxComboNode *rule=PsxComboAt(i,mk_combo_node[i]);
    if(mk_action_tick[i]>=rule->length[mode]){
        NativeIdleEnter(i);mk_action[i]=mk_combo_phase[i]=0;sample[i]=mk_idle_age[i]=0;oldmotion[i]=255;
    }
}
static u16 PsxComboAdvance(u8 i){
    mk_action_tick[i]++;
    return 0;
}
/* MKSTAT combo_air_pause/cap_elbow/cap_knee/air_combo_setup. */
SIZE_TUNED("no-tree-ter") static __attribute__((noinline)) void PsxAirComboInput(u8 i,u16 edge){
    u8 age=mk_action_tick[i],t=1-i;
    if(edge&BTN_A)mk_combo_buttons[i]|=1;
    if(edge&BTN_B)mk_combo_buttons[i]|=8;
    if(age==4){
        if(!PsxAirborne(t))
            mk_skill_tick[i]|=2;
        __asm__ __volatile__(".global mk_air_ground_checked\nmk_air_ground_checked:" ::: "memory");
    }
    u8 cpu=i&&!mk_game_mode;
    if(!(mk_skill_tick[i]&2)||age<(cpu?4:5)||(!cpu&&!mk_combo_buttons[i]))return;
    u8 knee=!cpu&&!(mk_combo_buttons[i]&1),blocked=mk_skill_tick[i]&1;
    u8 face=!attack_facing[t];
    s16 x=(s16)mk_x[t]*16+position_fraction[t]+(face?408:-408);
    mk_strike_kind[i]=knee?9:8;StartAction(i,knee?2:1);
    attack_facing[i]=face;NativeSetX(i,(s32)x*8192L+mk_motion_remainder[t]);
    mk_motion_remainder[i]=mk_motion_remainder[t];mk_jump_fraction[i]=mk_jump_fraction[t];
    mk_launch_height[i]=0;
    /* air_combo_setup matches full roots first; do_elbow/do_knee then
       init_special and ground integer Y to the owner's p_ganiy again.
       That grounding leaves the matched victim's fractional Y intact. */
    mk_prop_y[i]=0;mk_air_chain[i]=1;
    if(!blocked)mk_no_block[t]=1;
}
