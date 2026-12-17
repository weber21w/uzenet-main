#include <string.h>
#include "party_state.h"
#include "stage_handoff.h"

OregonPartyState oregon_party={
    .version=OREGON_PARTY_VERSION,.year=1848u,.ar_q8=768u,.month=3u,.day=1u,
    .alive=31u,.rng=0xa7u,.route=0xffu,.leg_md=20u,.sound=1u
};
uint8_t OregonPartyValid(const OregonPartyState *s){
    if(s->version!=OREGON_PARTY_VERSION || s->phase>OREGON_PHASE_HUNT_RETURN ||
       s->year<1848u || s->year>1899u || !s->month || s->month>12u ||
       !s->day || s->day>31u || !s->occupation || s->occupation>3u ||
       s->alive>31u || s->landmark>17u || s->next_landmark>17u ||
       s->pace>2u || s->rations>2u || s->health>139u || !s->rng ||
       (s->route!=0xffu && s->route>18u) || s->sound>1u || s->barlow_paid>1u)
        return 0;
    if((s->simulation_flags&0xc0u) ||
       ((s->simulation_flags&OREGON_FACTORS_READY) && !(s->simulation_flags&OREGON_SIM_READY)) ||
       s->cached_food>15u || s->cached_ration>4u || s->pending_acute>20u ||
       (s->blocked_item && s->blocked_item!=1u && (s->blocked_item<4u || s->blocked_item>6u))) return 0;
    if(s->leg_month>12u || s->weather>9u || s->temperature>5u || s->precip>1u || s->weather_ready>1u ||
       (s->health==139u && s->health_frac)) return 0;
    if(s->random_ready>1u || (s->random_ready &&
       (s->random_state[0]>129u || (s->random_state[1]&128u)))) return 0;
    uint8_t days=31u;
    if(s->month==2u) days=(s->year%4u)?28u:29u;
    else if(s->month==4u || s->month==6u || s->month==9u || s->month==11u) days=30u;
    if(s->day>days) return 0;
    for(uint8_t i=0;i<5u;i++){
        uint8_t n=0;
        while(n<10u && s->names[i][n]){
            uint8_t c=(uint8_t)s->names[i][n++];
            if(c<32u || c>126u) return 0;
        }
        if(n==10u) return 0;
    }
    return 1;
}
uint8_t OregonPartySave(uint8_t destination,const OregonPartyState *state){
    if(!OregonPartyValid(state)) return 0;
    return OregonHandoffSave(destination,(const uint8_t*)state,sizeof(*state));
}
uint8_t OregonPartyLoad(uint8_t destination,OregonPartyState *state){
    OregonPartyState incoming;
    uint8_t length;
    memset(&incoming,0,sizeof(incoming));
    if(!OregonHandoffLoad(destination,(uint8_t*)&incoming,sizeof(incoming),&length) ||
       !((length==sizeof(incoming)) || (length==105u && incoming.version==1u) ||
         (length==116u && incoming.version==2u) ||
         (length==122u && incoming.version==3u) ||
         (length==123u && incoming.version==4u))) return 0;
    if(length<sizeof(incoming)){
        incoming.version=OREGON_PARTY_VERSION;
        /* Older records cannot reconstruct a leg's unrecorded entry month. */
        if(length<123u) incoming.leg_month=incoming.month;
    }
    if(!OregonPartyValid(&incoming)) return 0;
    memcpy(state,&incoming,sizeof(incoming));
    return 1;
}
