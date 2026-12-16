#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "../data/ArduGolfPhysics.h"

static void test_timeout(void)
{
    uint16_t frames = 0u;
    uint8_t slow = 0u;

    for(uint16_t i = 1u; i < AG_PHYSICS_MAX_FRAMES; ++i)
    {
        assert(!ag_physics_watchdog_step(&frames, &slow,
                                         AG_PHYSICS_STOP_SPEED));
        assert(frames == i);
        assert(slow == 0u);
    }

    assert(ag_physics_watchdog_step(&frames, &slow,
                                    AG_PHYSICS_STOP_SPEED));
    assert(frames == AG_PHYSICS_MAX_FRAMES);
    assert(slow == 0u);

    /* Saturation prevents wraparound if a caller checks again before reset. */
    assert(ag_physics_watchdog_step(&frames, &slow,
                                    AG_PHYSICS_STOP_SPEED));
    assert(frames == AG_PHYSICS_MAX_FRAMES);
}

static void test_slow_stop(void)
{
    uint16_t frames = 0u;
    uint8_t slow = 0u;

    for(uint8_t i = 1u; i < AG_PHYSICS_STOP_MAX_FRAMES; ++i)
    {
        assert(!ag_physics_watchdog_step(&frames, &slow,
                                         AG_PHYSICS_STOP_SPEED - 1u));
        assert(slow == i);
    }
    assert(ag_physics_watchdog_step(&frames, &slow,
                                    AG_PHYSICS_STOP_SPEED - 1u));
    assert(slow == AG_PHYSICS_STOP_MAX_FRAMES);
}

static void test_motion_resets_slow_counter(void)
{
    uint16_t frames = 0u;
    uint8_t slow = 0u;

    for(uint8_t i = 0u; i < 12u; ++i)
        assert(!ag_physics_watchdog_step(&frames, &slow, 0u));
    assert(slow == 12u);

    assert(!ag_physics_watchdog_step(&frames, &slow,
                                     AG_PHYSICS_STOP_SPEED));
    assert(slow == 0u);

    ag_physics_watchdog_reset(&frames, &slow);
    assert(frames == 0u);
    assert(slow == 0u);
}

int main(void)
{
    test_timeout();
    test_slow_stop();
    test_motion_resets_slow_counter();
    puts("PASS physics watchdog timeout, slow-stop, saturation, and reset");
    return 0;
}
