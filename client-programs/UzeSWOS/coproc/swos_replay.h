#ifndef SWOS_REPLAY_H
#define SWOS_REPLAY_H

#include <stdint.h>
#include "swos_vm_iface.h"

/* Clear SPI-RAM replay ring buffer (0x1C000..0x1FFFF: 128 frames x 128 B = 16 KiB) */
void swos_replay_reset(void);

/* Append one 128-byte match snapshot at 30 Hz (no-op while replaying) */
void swos_replay_record(const SwosVmFrame *frame);

/* Begin zoomed-in half-speed slow-motion Action Replay of the last max_frames ticks */
uint8_t swos_replay_start(uint8_t max_frames);

/* Stop replay immediately (e.g. player pressed A/B to skip) */
void swos_replay_stop(void);

/* Returns 1 while Action Replay is active */
uint8_t swos_replay_active(void);

/* Fetch current slow-motion replay frame from SPI RAM into out_frame and advance.
 * Returns 1 while replay continues, 0 once finished. */
uint8_t swos_replay_step(SwosVmFrame *out_frame);

#endif /* SWOS_REPLAY_H */
