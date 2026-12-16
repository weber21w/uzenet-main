#ifndef ARDUGOLF_CONTROL_H
#define ARDUGOLF_CONTROL_H

#include <stdbool.h>
#include <stdint.h>

#define AG_YAW_SPEED_MIN 1u
#define AG_YAW_SPEED_MAX 255u
#define AG_YAW_SPEED_FINE 8u

static inline uint8_t ag_step_yaw_speed(uint8_t speed, bool turning)
{
    if(turning)
    {
        uint16_t next = (uint16_t)speed + (uint16_t)(speed / 4u) + 2u;
        return (next > AG_YAW_SPEED_MAX) ? AG_YAW_SPEED_MAX : (uint8_t)next;
    }

    if(speed <= AG_YAW_SPEED_MIN)
        return AG_YAW_SPEED_MIN;

    const uint8_t decel = (uint8_t)(speed / 4u + 1u);
    return (speed > decel) ? (uint8_t)(speed - decel) : AG_YAW_SPEED_MIN;
}

typedef enum
{
    AG_ROLL_CONTINUE,
    AG_ROLL_STOPPED,
    AG_ROLL_OUT_OF_BOUNDS,
    AG_ROLL_IN_HOLE,
} ag_roll_result;

static inline ag_roll_result ag_classify_roll_result(
    bool stopped, bool out_of_bounds, bool in_hole)
{
    if(out_of_bounds)
        return AG_ROLL_OUT_OF_BOUNDS;
    if(in_hole)
        return AG_ROLL_IN_HOLE;
    if(stopped)
        return AG_ROLL_STOPPED;
    return AG_ROLL_CONTINUE;
}

#endif
