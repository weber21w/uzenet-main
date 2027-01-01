/* MKJOY JOY_RUN sleeps between run_setup and its first stamina reduction.
 * MKINIT raises both bars after all fighter/projectile process visits. */
#define PSX_FULL_STAMINA 48
#define PSX_STAMINA_DELAY 40
#define run_velocity object_velocity
u8 mk_stamina[2]={PSX_FULL_STAMINA,PSX_FULL_STAMINA};
/* Cache the visited image once, independently of displayed frames and collision
 * queries. The table expands the source's next_anirate sleeps and callbacks. */
static void RunFrame(u8 i){
    Read(PSX_RUN_TABLE+((u16)PsxOwnSlot(i)*PSX_RUN_FIELDS+mk_run_tick[i])*2,native_walk_saved+i,2);
    if(native_walk_saved[i]&0x8000)AudioFootstep(MK_FOOTSTEP_BASE+(mk_game_ticks&3));
}
_Static_assert(PSX_RUN_FIELDS==PSX_FULL_STAMINA+2,"Run wake table must include exhaustion");
static void RunReset(u8 i){
    mk_stamina[i]=PSX_FULL_STAMINA;
    mk_running[i]=mk_run_delay[i]=mk_run_tick[i]=0;
    NativeStop(i);
}
static void RunStep(u8 i,u16 keys){
    u8 eligible=CanControl(i)&&!(mk_action[i]|mk_native_jump[i]|mk_stance[i]|mk_guard_stun[i]);
    u16 horizontal=keys&BTN_RIGHT?BTN_RIGHT:keys&BTN_LEFT;
    if(!eligible){mk_running[i]=mk_run_tick[i]=0;return;}
    if(mk_running[i]){
        /* JRUN3: angle_scan already ran in NativeGroundControl. Even a
           direction release drains once before stop_me/reaction_exit. */
        mk_run_tick[i]++;RunFrame(i);mk_run_delay[i]=PSX_STAMINA_DELAY;
        if(mk_stamina[i]){
            mk_stamina[i]--;
            if((keys&(attack_facing[i]?BTN_LEFT:BTN_RIGHT))&&run_velocity[i]!=(horizontal==BTN_RIGHT?-PSX_RUN_VELOCITY:PSX_RUN_VELOCITY))return;
        }
        NativeIdleEnter(i);mk_movement_done[i]=3;mk_running[i]=0;return;
    }
    if(mk_movement_done[i]==3||!(keys&MK_KEY_RUN)||oldmotion[i]==1||(oldmotion[i]!=2&&horizontal!=(attack_facing[i]?BTN_LEFT:BTN_RIGHT)))return;
    if(!mk_stamina[i]){mk_run_delay[i]=PSX_STAMINA_DELAY;return;}
    /* run_setup changes velocity, not the image. init_anirate displays the
       first run image at the next wake. Save the actual preceding picture. */
    native_walk_saved[i]=PsxPictureAt(i,1).faceid;
    NativeMove(i,NativeOtherRight(i)?PSX_RUN_VELOCITY:-PSX_RUN_VELOCITY);
    mk_running[i]=1;mk_run_tick[i]=0;
    AudioHit(FighterByte(i,FIGHTER(run_sfx)),i);
}
static void RunBars(void){
    for(u8 i=0;i<2;i++){
        if(mk_run_delay[i])mk_run_delay[i]--;
        else if(mk_stamina[i]<PSX_FULL_STAMINA)mk_stamina[i]++;
    }
}
