static void __attribute__((optimize("tree-ter"))) PlayerTickReference(u16 buttons,u8 who){
    /* NES $81d6 tests the starting center before movement and melee.
     * Keep pickup redraw work separate from that independent dispatch. */
    u8 collect_x=(player_px>>1)+4,collect_y=(player_py>>1)+4;
    collect_fraction=(player_px&1)|((player_py&1)<<1);
    u8 prior_work=interaction_work,pickup_work=0;
    u8 bomb=!!(buttons&(BTN_B|BTN_X)),bomb_pressed=bomb&&!bomb_held;
    bomb_held=bomb;
    player_firing=!!(buttons&BTN_A);
    if(player_notice&&!--player_notice)GAME_METRIC(player_dirty=1);
    if(player_invulnerable&&!--player_invulnerable)GAME_METRIC(player_dirty=1);
    if(!player_teleport&&player_attack){
        if(--player_attack==128)player_attack=0;
        /* NES $8b80: one update per melee stage with speed equipment,
         * two without. Stun uses its independent, unscaled countdown. */
        if(player_attack&&player_attack<128&&(player_upgrades&4))--player_attack;
    }
    if(!player_health&&!(dead_players&(GameBit(who)))){
        if(!interaction_work)PlayerDeath(who);
        return;
    }
    if((buttons&BTN_START)&&!player_health){dead_players&=~(GameBit(who));player_health=HealthLimit();player_invulnerable=60;GAME_METRIC(player_dirty=1);}
    if(player_health&&TeleportTick(buttons,who))goto player_view;
    /* NES $81d6/$85fd enters exits before the movement dispatch. In
     * particular, do not overwrite the suspended actor-scan cursor in
     * $75 or relink the player via a movement that the NES never ran. */
    if(player_health&&!interaction_work){
        u8 object=ContactAt(collect_x,collect_y,0);
        u8 kind=object?NesRead(0x400+object-1):0;
        /* $81d6 consumes ordinary pickups before the movement/melee pass.
         * Their redraw must not suppress that pass's independent attack. */
        if(kind>=0x2e){
            Touch(object);pickup_work=interaction_work;interaction_work=0;
        }
        /* $8335 sets the stun mode before the movement dispatch. */
        if(kind==1){Touch(object);goto player_view;}
        if(object&&(kind&254)==16){
            Touch(object);
            if(player_exit)goto player_view;
        }
    }
    if(player_health){
        if(bomb_pressed&&player_bombs&&bomb_cursor==128){
            --player_bombs;bomb_cursor=0;bomb_class=player_class|((player_upgrades&8)>>1);NesWrite(4,64|player_class|(player_upgrades&8));NesWrite(0x86,0);
            GameSound(SFX_BOMB);
        }
        s8 x=!!(buttons&BTN_RIGHT)-!!(buttons&BTN_LEFT);
        s8 y=!!(buttons&BTN_DOWN)-!!(buttons&BTN_UP);
        if((x||y)&&(player_effects[0]&64)&&!(game_frame&24)){
            u8 d=(Facing(x,y)^((u8)game_frame>>5))&7;
            x=(s8)pgm_read_byte(dx+d);y=(s8)pgm_read_byte(dy+d);
        }
        /* A queued door/wall redraw consumes world work, not movement.
         * Stop only when this move itself starts a new interaction. Touch
         * and BumpMonster still defer additional edits when work is busy. */
        /* NES base melee cooldown is two ticks: the contact tick and one
         * recovery tick. A successful move below replaces the old dagger
         * state, as $8cd9 does, so the next contact can start a new attack. */
        /* NES $869f/$8da1: potion takes priority over movement and fire,
         * even when empty, held, or waiting for an active sweep. */
        if((x||y)&&!bomb&&!(player_attack&128)&&!player_firing){
            u16 movement=PlayerMotion(x,y,who,prior_work);x=movement;y=movement>>8;
        }
        /* NES $8da2 has one projectile per player and no repeat cooldown.
         * Fire holds position; a freed projectile can be born next tick. */
        if(!bomb&&!player_transition&&!interaction_work&&(buttons&BTN_A)&&!(player_attack&128)){
            Shot *shot=shots+who;
            if(!shot->life){
                /* NES $8dc7: a newly launched shot replaces melee state.
                 * An existing projectile leaves that state unchanged. */
                player_attack=0;
                if(player_effects[3])--player_effects[3];else player_effects[0]&=~16;
                if(x||y)player_direction=Facing(x,y);
                u8 i=who;
                LobWrite(0x1d+i,0);
                *shot=(Shot){player_px+6,player_py+6,player_direction,64};
                GAME_METRIC(++player_attacks);GAME_METRIC(++player_shots);GameSound(SFX_SHOT);
            }
        }
    }

    if(player_health&&!interaction_work&&!pickup_work)CollectAt(collect_x,collect_y);
player_view:
    interaction_work|=pickup_work;
    player_pose=player_teleport?255:player_exit?14:(player_attack>6&&player_attack<128?16:((player_moves/8)&1)*8)+player_direction;
    if((player_effects[0]&1)&&!(game_frame&1))player_pose=255;
    GAME_METRIC(player_dirty=0); /* HUD values are compared when drawing; position is cosmetic. */
    CameraUpdate(1);
}
