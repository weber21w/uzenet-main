/* Original bank2 charge/release and accelerated spin clock. These helpers
 * are staged for the full sword port; no room-specific armor exceptions. */
static u8 BottleChargeStep(u8 *charge,u8 holding,u8 near_npc,u8 cooldown){
    if(holding){
        if(*charge==40)return 0;
        return ++*charge==40?1:0; /* Original charged jingle, once. */
    }
    if(!near_npc && *charge==40 && cooldown)return 0;
    u8 spin=!near_npc && *charge==40;
    *charge=0;return spin?2:0;
}
static u8 BottleSpinStep(u8 *left,u8 frame){
    u8 pose=(--*left)>>2;
    if(!(frame&3))--*left;
    if(*left&128)*left=0;
    return pose;
}
