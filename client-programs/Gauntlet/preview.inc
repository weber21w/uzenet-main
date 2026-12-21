extern volatile u8 player_attack,player_exit,player_teleport;
extern u8 player_upgrades,player_effects[];
extern u16 local_input;
extern u8 input_latched;
extern u8 Facing(s8 x,s8 y);
/* Same terrain footprint as PlayerObstruction, without its actor-list scan.
 * No cached NES state is needed: rendering has already borrowed that storage. */
extern u16 PreviewObstruction(s16 x,s16 y);
static void Step(HeroPreview *v,u16 pad){
    if(pad&(BTN_A|BTN_B|BTN_X))return; /* Fire and potion hold position. */
    s8 dx=!!(pad&BTN_RIGHT)-!!(pad&BTN_LEFT),dy=!!(pad&BTN_DOWN)-!!(pad&BTN_UP);
    if(!(dx||dy))return;
    u8 speed=pgm_read_byte((dx&&dy?hero_diagonal:hero_speed)+player_class+(player_upgrades&4));
    u8 moved=0;
    /* Conservative axis sliding. Failed probes never dispatch interactions. */
    for(u8 axis=0;axis<2;++axis){
        if(!(axis?dy:dx))continue;
        for(u8 n=speed;n;--n){
            s16 x=v->x+(axis?0:dx*n),y=v->y+(axis?dy*n:0);
            if(PreviewObstruction(x,y))continue;
            v->x=x&511;v->y=y;moved=1;break;
        }
    }
    v->pose=Facing(dx,dy)+(moved?((GetVsyncCounter()>>2)&1)*8:0);
}
void PreviewLocal(HeroPreview *v){
    if(link_state!=3 || (u16)(GetVsyncCounter()-preview_confirm)>=8 ||
       monster_paused || !player_health || player_transition || player_exit ||
       player_teleport || player_attack || v->pose==255 || (player_effects[0]&64))return;
    u16 pending=input_latched?local_input:0;
    if((pending|preview_pad)&(BTN_START|BTN_SELECT))return;
    if(input_latched)Step(v,pending);
    Step(v,preview_pad);
}
