#pragma once
#include <stdint.h>

#define OREGON_PARTY_VERSION 5u
#define OREGON_RAFT_STAGE 1u
#define OREGON_JOURNEY_STAGE 2u
enum { OREGON_PHASE_TRAIL, OREGON_PHASE_RAFT, OREGON_PHASE_ARRIVED, OREGON_PHASE_DEAD,
       OREGON_PHASE_HUNT, OREGON_PHASE_HUNT_RETURN };

/* Version-5 wire format: 165 bytes; version-1/2/3/4 prefixes remain loadable.
 * Original TOMB and FLOAT cleanup retain their distinct swap rules. Items follow
 * TRADE.LIB: oxen, clothing, bullets, wheels, axles, tongues, food. Cash is in
 * exact five-cent units. condition/duration retain the five H1/H2 slots; the
 * daily simulation preserves fractional health, weather, snow and fatigue. */
typedef struct __attribute__((packed)) {
    uint8_t version, phase;
    char names[5][10];
    uint16_t items[7], money, year, ar_q8, leg_remaining, miles, hunt_raw_score;
    int8_t condition[5];
    uint8_t duration[5];
    uint8_t health, pace, rations, month, day, occupation, alive, landmark;
    uint8_t talk, rng, crossed, leg_prompt, route, next_landmark, leg_md, sound, barlow_paid;
    /* Daily simulation Q8.8 carries; existing whole fields retain their offsets. */
    uint16_t snow_q8, fatigue_q8;
    uint8_t health_frac, weather, temperature, precip, weather_ready;
    uint8_t miles_frac, leg_frac;
    /* Applesoft stored float, big-endian mantissa; separate from minigame rng. */
    uint8_t random_state[5], random_ready;
    /* RE(11) is frozen at leg entry, including rests and month changes. */
    uint8_t leg_month;
    /* Authoritative Applesoft stored floats; the earlier fields remain UI and
     * legacy-checkpoint mirrors. Preserve all prefix offsets. */
    uint8_t simulation[6][5], cached_clothing[5];
    uint16_t cached_speed_q8;
    uint8_t cached_food, cached_ration, simulation_flags;
    uint8_t blocked_item, pending_acute;
} OregonPartyState;
typedef char OregonPartyWireSize[(sizeof(OregonPartyState)==165u)?1:-1];
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error Oregon party wire format requires a little-endian target
#endif

enum { OREGON_FLOAT_HEALTH, OREGON_FLOAT_WATER, OREGON_FLOAT_SNOW,
       OREGON_FLOAT_FATIGUE, OREGON_FLOAT_MILES, OREGON_FLOAT_REMAINING };
enum { OREGON_OX_HALF=1u, OREGON_SIM_READY=2u, OREGON_FACTORS_READY=4u,
       OREGON_TRAVEL_PENDING=8u, OREGON_MENU_REQUEST=16u, OREGON_DEATH_NO_TOMB=32u };
extern OregonPartyState oregon_party;
uint8_t OregonPartyValid(const OregonPartyState *state);
uint8_t OregonPartySave(uint8_t destination,const OregonPartyState *state);
uint8_t OregonPartyLoad(uint8_t destination,OregonPartyState *state);
