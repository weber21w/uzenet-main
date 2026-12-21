/* Eight physical serial buttons; later SNES actions use game-side chords.
 * The virtual command word retains the existing gameplay/protocol ABI. */
static u16 Gamepad(u8 port){
    u8 raw=ReadJoypad(port);
#if LA_PAD8_NES
    raw=(raw&252)|((raw&1)<<1)|((raw&2)>>1);
#endif
    u8 directions=raw&240;
    if((raw&12)==12)return directions|(link_ready?BTN_START|BTN_SL|BTN_SR:BTN_START|BTN_SELECT);
    if((raw&4) && (raw&3))return directions|BTN_SELECT|((u16)(raw&3)<<10);
    if(raw&BTN_START){
        if(raw&1)return directions|BTN_X;
        if(raw&2)return directions|BTN_START|BTN_Y;
        if(raw&BTN_UP)return (directions&~BTN_UP)|BTN_START|BTN_X;
#ifndef BOSS_ARENA
        /* Start is a modifier in the current gameplay prototype. Delay its
           virtual edge until a chord is complete; menus still accept Start. */
        if(screen==4 && raw==BTN_START)return 0;
#endif
    }
    return (raw&253)|((u16)(raw&2)<<7);
}
