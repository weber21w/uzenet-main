#ifndef NHL_TRANSFER_QUEUE_H
#define NHL_TRANSFER_QUEUE_H
#include <stdint.h>

/* Numeric NMI queue accounting only. No addresses, pixels or device I/O. */
typedef struct {
    uint16_t length;
    uint8_t type;
} nhl_transfer_item;

typedef struct {
    uint16_t head, tail, budget, palette_length;
    uint8_t oam_ready;
} nhl_transfer_state;

typedef struct {
    uint32_t queued_programmed_bytes, palette_programmed_bytes;
    uint32_t work_cycles;
    uint16_t entries_consumed, immediate_entries;
    uint8_t oam_sent, blocked, clock_supported;
} nhl_transfer_result;

typedef struct {
    uint16_t scanline, hcycle, refresh_pos;
    uint8_t field_bit;
} nhl_transfer_clock;

/* Returns -1 for an invalid ring description. State is unchanged on error.
 * Programmed lengths are numeric register lengths, not elapsed CPU cycles.
 * A zero DMA register length's physical meaning is outside this accounting API. */
int nhl_transfer_drain(nhl_transfer_state *state,
                       const nhl_transfer_item *items, unsigned count,
                       nhl_transfer_result *result);

/* Advance original-system master-cycle work through the observed revision-2
 * refresh schedule and NTSC short line. No guest instructions or device I/O.
 * This is phase-local clock arithmetic, not a complete interrupt scheduler. */
int nhl_transfer_advance(nhl_transfer_clock *clock, uint32_t work_cycles,
                         uint32_t *elapsed_cycles);
#endif
