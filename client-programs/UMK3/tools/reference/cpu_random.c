/* GPL-3.0-or-later. MKUTIL.C randomize/nrand/random/randu/randper.
 * Model PS1 signed16 state, signed32 products and unsigned32 LONG explicitly.
 * Original negative signed shifts and narrowing are expressed with unsigned
 * arithmetic to keep the reference portable and suitable for sanitizers.
 * This is a source-derived reference, not a claim of retail instruction or
 * native AI call-order parity. The production AVR planner is unchanged.
 */
#include "cpu_random.h"
static int32_t signed16(uint16_t value){
    return value<UINT16_C(0x8000)?(int32_t)value:(int32_t)value-INT32_C(65536);
}
void umk3_random_seed(Umk3Random *state,uint16_t first,uint16_t second){
    state->first=first;state->second=second;
    state->addend=(uint16_t)((signed16(first)*signed16(second))/INT32_C(3));
}
#ifndef UMK3_NRAND_EXTERNAL
uint16_t umk3_nrand(Umk3Random *state){
    uint16_t mixed=(uint16_t)((uint32_t)state->second*32u+
        (uint32_t)state->addend*8u-1u);
    uint16_t result=(uint16_t)(((state->first^mixed)-state->second)^state->addend);
    state->addend=(uint16_t)(state->addend+1u);
    if(signed16(state->addend)>signed16(state->second))
        state->addend=(uint16_t)(state->addend+1u);
    state->first=state->second;state->second=result;
    return result;
}
#endif
uint32_t umk3_random(Umk3Random *state){
    int32_t first=signed16(umk3_nrand(state));
    int32_t second=signed16(umk3_nrand(state));
    return (uint32_t)(first*second);
}
uint32_t umk3_randu(Umk3Random *state,uint32_t range){
    return range?umk3_random(state)%range+1u:0u;
}
uint8_t umk3_randper(Umk3Random *state,uint16_t probability){
    return (uint8_t)(((umk3_random(state)>>7)%1000u)<probability);
}
