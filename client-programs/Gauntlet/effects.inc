/* NES temporary equipment ($aa, $13, $17, $19). Bit 3 is retained even
 * though the original game has no consumer for it. Repellent's existing
 * separate flag/timer remains unchanged for historical TAS checkpoints. */
#if GAUNTLET_TAS_COMPAT || GAUNTLET_C_REFERENCE
static u8 EffectPickup(u8 kind){
    if(kind>=54&&kind<=59){
        player_effects[0]|=GameBit(kind-54);
        if(kind==54)player_effects[1]+=11;
        if(kind==55){player_repellent=1;player_repellent_time+=11;}
        if(kind==58)player_effects[3]+=11;
        if(kind==59){player_effects[0]&=~64;player_effects[2]+=60;}
        return 0x10;
    }
    if(kind==70){
        if(!(player_effects[0]&32)){player_effects[0]|=64;player_effects[2]+=2;return 0x12;}
        return 255; /* Consume without restarting an effect or sound. */
    }
    if(kind==63){NesWrite(0xc5,NesRead(0xc5)|32);return 0x13;}
    return 0;
}
#else
extern u8 EffectPickup(u8 kind);
#endif
extern void EffectsClock(void);
static u8 EffectDirection(u8 slot,u8 kind,u8 direction){
    return player_effects[0]&1?(slot^(game_frame>>8)^kind)&7:direction;
}
#if !GAUNTLET_C_REFERENCE
extern u16 Pursuit(u8 slot,const Monster *m,u8 wrap);
#endif
