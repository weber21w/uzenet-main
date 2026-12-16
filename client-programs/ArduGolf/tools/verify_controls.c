#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "../data/ArduGolfControl.h"

int main(void)
{
    /* The Patch 15 bug: speed 0 while idle must not wrap to 255. */
    assert(ag_step_yaw_speed(0u, false) == AG_YAW_SPEED_MIN);
    assert(ag_step_yaw_speed(1u, false) == AG_YAW_SPEED_MIN);

    for(uint16_t speed = 0u; speed <= 255u; ++speed)
    {
        const uint8_t idle = ag_step_yaw_speed((uint8_t)speed, false);
        const uint8_t turn = ag_step_yaw_speed((uint8_t)speed, true);
        assert(idle >= AG_YAW_SPEED_MIN);
        assert(idle <= (speed < AG_YAW_SPEED_MIN ? AG_YAW_SPEED_MIN : speed));
        assert(turn >= (uint8_t)speed || speed == 255u);
    }

    uint8_t speed = 0u;
    for(uint8_t i = 0u; i < 32u; ++i)
    {
        speed = ag_step_yaw_speed(speed, false);
        assert(speed == AG_YAW_SPEED_MIN);
    }
    for(uint8_t i = 0u; i < 32u; ++i)
        speed = ag_step_yaw_speed(speed, true);
    assert(speed == AG_YAW_SPEED_MAX);
    for(uint8_t i = 0u; i < 32u; ++i)
        speed = ag_step_yaw_speed(speed, false);
    assert(speed == AG_YAW_SPEED_MIN);

    /* Outcome priority: OOB and cup detection must beat the stopped path. */
    assert(ag_classify_roll_result(false, false, false) == AG_ROLL_CONTINUE);
    assert(ag_classify_roll_result(true, false, false) == AG_ROLL_STOPPED);
    assert(ag_classify_roll_result(true, false, true) == AG_ROLL_IN_HOLE);
    assert(ag_classify_roll_result(false, false, true) == AG_ROLL_IN_HOLE);
    assert(ag_classify_roll_result(true, true, false) == AG_ROLL_OUT_OF_BOUNDS);
    assert(ag_classify_roll_result(true, true, true) == AG_ROLL_OUT_OF_BOUNDS);

    puts("PASS control acceleration and rolling outcome priority");
    return 0;
}
