#ifndef RADIO_RECOVERY_H
#define RADIO_RECOVERY_H
#include <stdint.h>
#include "radio_jitter_layout.h"

/* Three 262-sample line groups are consumed each video field. */
#define RADIO_STALL_BANK_BYTES       786UL
#define RADIO_STALL_PROBE_FRAMES      30u
#define RADIO_STALL_RESTART_FRAMES    60u
#define RADIO_STALL_PONG_GRACE_FRAMES  15u
#define RADIO_STALL_CONNECT_FRAMES  1200u
#define RADIO_STALL_NETWORK_FRAMES  1200u
#define RADIO_STALL_PING_FRAMES      720u
/* Preserve the early probe with the larger startup reserve. A nearly full
 * ring may still be quiet because of intentional server backpressure. */
#define RADIO_STALL_BUFFER_LIMIT  (UR_RADIO_PREBUFFER_SAMPLES * 3UL / 4UL)

static uint8_t radio_recovery_probe_due(uint16_t age,uint32_t buffer,
                                        uint8_t playing,uint8_t connecting,uint8_t failed)
{
    if(failed)return age>=RADIO_STALL_PROBE_FRAMES;
    if(connecting)return age>=RADIO_STALL_CONNECT_FRAMES;
    /* A halted player consumes no PCM. A reserve above the normal playing
     * target can still be below the resume threshold, so silence must probe
     * the link regardless of that buffer's size. */
    return age>=RADIO_STALL_PROBE_FRAMES && (!playing || buffer<RADIO_STALL_BUFFER_LIMIT);
}

static uint16_t radio_recovery_pong_frames(uint32_t buffer)
{
    /* A TCP retry needs a network budget independent of audio remaining.
     * The cooperative main loop keeps rendering and consuming PCM while
     * waiting; new audio cancels the probe without restarting the ESP.
     * Captured TCP retries back off beyond three seconds. Allow twelve
     * seconds before resetting a silent link, including with an empty ring. */
    (void)buffer;
    return RADIO_STALL_PING_FRAMES;
}

static uint8_t radio_recovery_restart_due(uint16_t age,uint32_t buffer,
                                          uint8_t failed)
{
    /* A PONG does not prove the station stalled: mobile delivery can pause
     * while useful audio remains. Spend the retained reserve before replacing
     * its source worker. Explicit source failures still recover immediately. */
    (void)age;
    return failed || buffer<15UL*RADIO_STALL_BANK_BYTES;
}
#endif
