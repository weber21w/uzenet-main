#pragma once
#include <stdint.h>

/*
 * Interactive hunting field.
 *
 * The recovered language-card engine supplies the exact logical rules,
 * regional scenery/sprites, RNG, controls, projectiles and raw-meat ranges.
 * Original instruction-paced raster timing remains an accepted platform
 * approximation; see docs/RESIDENT_HUNTING.md for evidence and input scope.
 */
typedef struct OregonHuntResult {
    uint16_t bullets_left;
    uint16_t raw_meat_score;
    uint8_t aborted;
} OregonHuntResult;

void OregonHuntRun(uint16_t bullets,
                   uint8_t original_flag_mid,
                   uint8_t original_flag_late,
                   uint8_t original_flag_early,
                   uint8_t original_flag_one,
                   uint8_t original_region,
                   uint8_t rng_state[6],
                   OregonHuntResult *result);
