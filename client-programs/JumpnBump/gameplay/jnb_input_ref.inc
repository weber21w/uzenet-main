/* Canonical C input collection for fallback builds and differential tests. */
#if !JNB_LINK_CABLE
static void collect_input(void)
{
    for(u8 i=0;i<MAX_PLAYERS;++i){
        JNB_REMEMBER_PAD(&player[i]);
        if(!(player_enabled & (1u<<i))){
            player[i].pad=0;
            continue;
        }
        if(bot_enabled & (1u<<i)) bot_input(i);
        else player[i].pad=(u8)ReadJoypad(i) & (u8)~BTN_UP;
    }
}
#endif
#if JNB_LINK_CABLE || JNB_UZENET || defined(JNB_AVR_INPUT_TEST)
static void __attribute__((unused)) apply_input_pads(const u8 *pads,u8 human_mask)
{
    for(u8 i=0;i<MAX_PLAYERS;++i){
        JNB_REMEMBER_PAD(&player[i]);
        if(human_mask & (u8)(1u<<i)) player[i].pad=pads[i];
        else bot_input(i);
    }
}
#endif
