/* Independent movement orchestration; the reference follows NES probes. */
#if GAUNTLET_TAS_COMPAT
static u16 PlayerMotion(s8 x,s8 y,u8 who,u8 prior_work){
            /* NES $8723 shares the clearance scratch slot with the actor
             * scan resume cursor. Movement probes overwrite it with X. */
#if GAUNTLET_TAS_COMPAT
            /* NES-BUG-002: normal builds retain the suspended scan cursor. */
            NesWrite(0x75,who);
#endif
            /* Recovery blocks displacement, but $8723 still ran first. */
            if(player_attack==17)goto done;
            u8 old_moves=player_moves;
            /* NES $8be7: a diagonal with zero terrain clearance tries the
             * vertical component first, then horizontal, at cardinal speed.
             * Actor obstructions retain the melee path. */
            u16 diagonal_contact=x&&y?PlayerObstruction((s16)player_px+x,(s16)player_py+y):0;
            if(diagonal_contact==1){
                if(!PlayerObstruction(player_px,(s16)player_py+y))x=0;
                else if(!PlayerObstruction((s16)player_px+x,player_py))y=0;
                else {
                    /* NES $8c05/$86f3: both cardinal fallbacks are blocked.
                     * Stop; do not turn a blocked fallback into melee. */
                    player_direction=Facing(x,y);player_attack=0;
                    goto done;
                }
            }
            player_direction=Facing(x,y);
            /* A <=4px step cannot skip an 8px obstacle with a 16px box.
             * Check the full endpoint once; sweep only when approaching a wall. */
            u8 speed=pgm_read_byte((x&&y?hero_diagonal:hero_speed)+(player_class|(player_upgrades&4)));
            /* Test a diagonal as one displacement. An axis-only intermediate
             * can overlap a clipped corner that the actual diagonal clears. */
            u8 diagonal_clear=x&&y&&!PlayerObstruction((s16)player_px+x*speed,(s16)player_py+y*speed);
            /* NES $8723 supplies one shared diagonal clearance. A partial
             * diagonal remains diagonal instead of completing one axis. */
            if(x&&y&&!diagonal_clear&&speed>1&&!diagonal_contact){
                do {
                    --speed;
                    diagonal_clear=!PlayerObstruction((s16)player_px+x*speed,(s16)player_py+y*speed);
                }while(speed>1&&!diagonal_clear);
            }
            if(diagonal_clear){
                player_px+=x*speed;player_py+=y*speed;player_moves+=2*speed;player_attack=0;
            }else if(x&&y&&(diagonal_contact&768)){
                /* NES $8be7/$8c30: blocked diagonal actor contact enters
                 * melee before either axis advances. Only terrain slides. */
                PlayerBumpAt((s16)player_px+x,(s16)player_py+y);
            }else{
                if(x)PlayerAxis(x,0,speed,!y,prior_work);
                if(y&&!player_transition&&interaction_work==prior_work)PlayerAxis(0,y,speed,!x,prior_work);
            }
            player_px&=511;
            player_x=player_px>>3;player_y=player_py>>3;
            /* NES $8d05/$8d4b relinks even within the same column. The
             * scheduler can resume through this player record afterward. */
            if(old_moves!=(u8)player_moves)PlayerRelink(who);
done:return (u8)x|((u16)(u8)y<<8);
}
#else
extern u16 PlayerMotion(s8 x,s8 y,u8 who,u8 prior_work);
static const u8 hero_speed[8] PROGMEM __attribute__((used));
static const u8 hero_diagonal[8] PROGMEM __attribute__((used));
asm(".global Facing,hero_speed,hero_diagonal");
#endif
