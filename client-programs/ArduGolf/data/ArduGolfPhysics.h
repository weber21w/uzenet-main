#ifndef ARDUGOLF_PHYSICS_H
#define ARDUGOLF_PHYSICS_H

#include <stdbool.h>
#include <stdint.h>

/* physics_step() runs once per rendered 30 Hz game frame and performs four
 * internal integration substeps.  Keep the watchdog in rendered frames so the
 * timeout remains 60 seconds regardless of the substep count. */
#define AG_PHYSICS_MAX_FRAMES       (30u * 60u)
#define AG_PHYSICS_STOP_SPEED       256u
#define AG_PHYSICS_STOP_MAX_FRAMES  30u

static inline void ag_physics_watchdog_reset(
    uint16_t *frames, uint8_t *slow_frames)
{
    *frames = 0u;
    *slow_frames = 0u;
}

static inline bool ag_physics_watchdog_step(
    uint16_t *frames, uint8_t *slow_frames, uint16_t max_abs_velocity)
{
    if(*frames < AG_PHYSICS_MAX_FRAMES)
        ++*frames;

    if(max_abs_velocity < AG_PHYSICS_STOP_SPEED)
    {
        if(*slow_frames < AG_PHYSICS_STOP_MAX_FRAMES)
            ++*slow_frames;
    }
    else
    {
        *slow_frames = 0u;
    }

    return *frames >= AG_PHYSICS_MAX_FRAMES ||
           *slow_frames >= AG_PHYSICS_STOP_MAX_FRAMES;
}

#endif
