/* Physical SNES controls mapped to the combat engine's action bits.
 * Y/B punch, X/A kick, L/R block. Menu controls remain A/Start and B.
 * SL/SR bits carry distinct low attacks inside the engine; physical shoulders
 * map exclusively to block. Select-modified debug controls remain physical.
 */
volatile u8 mk_game_mode=1,mk_difficulty=1,mk_title_choice;
static u16 mk_cpu_keys;
/* Distance between the fighters' roots. */
static u8 __attribute__((noinline,section(".progmem.gcc.mk_helpers"))) Gap(void){return mk_x[0]<mk_x[1]?mk_x[1]-mk_x[0]:mk_x[0]-mk_x[1];}
static u16 CombatKeys(u8 player){
    u16 raw=player&&!mk_game_mode?mk_cpu_keys:ReadJoypad(player);
#if MK_NET
    if(mk_net_active)raw=mk_net_keys[player]&~(BTN_START|BTN_SELECT);
#endif
    if(raw&BTN_SELECT)return raw; /* Existing Select-modified debug controls. */
    u16 keys=raw&(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT|BTN_START);
    if(raw&BTN_Y)keys|=BTN_A;
    if(raw&BTN_B)keys|=BTN_SL;
    if(raw&BTN_X)keys|=BTN_B;
    if(raw&BTN_A)keys|=BTN_SR;
    if(raw&(BTN_SL|BTN_SR))keys|=BTN_X;
    u16 forward=mk_x[1-player]<mk_x[player]?BTN_LEFT:BTN_RIGHT;
    if((raw&BTN_B)&&(raw&forward)&&Gap()<=24)keys|=BTN_Y;
    return keys;
}
