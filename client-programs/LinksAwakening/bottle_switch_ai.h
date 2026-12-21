/* Original switch-block animation stages. The caller preserves per-file state
 * and freezes interactive motion while a stage is active. Returned bits mark
 * a new four-tile image for class A (DB) and/or B (DC). */
static u8 BottleSwitchStart(u8 *stage,u8 *timer,u8 hit){
    if(!hit || *stage)return 0;
    *stage=1;*timer=24;return 1;
}
static u8 BottleSwitchStep(u8 *stage,u8 *state){
    if(!*stage)return 0;
    u8 next=*stage+1,paint=0;
    if(next==3)*state^=2;
    if(next==4 || next==8)paint|=1;
    if(next==6 || next==10)paint|=2;
    *stage=next==10?0:next;return paint;
}
