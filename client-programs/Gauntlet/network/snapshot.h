#ifndef GAUNTLET_SNAPSHOT_H
#define GAUNTLET_SNAPSHOT_H
#include <stdint.h>
#define GN_SNAPSHOT_BLOCK 128
#define GN_SNAPSHOT_BLOCKS 239
#define GN_SNAPSHOT_BYTES 30592UL

/* Exact XOR delta against the selected SD level variant; last two blocks use
 * zero as baseline. 0 length means 128 literal XOR bytes. Other lengths are
 * zero/literal runs: low 7 bits + 1 bytes; bit 7 set = literal payload follows.
 * Output is <=128 bytes. Input and output buffers must not overlap.
 * An unchanged block encodes as [127]; the container omits these blocks. */
uint8_t GnDeltaEncode(const uint8_t *state,const uint8_t *base,uint8_t *out);
/* In-place XOR onto the exact baseline. Malformed records return zero and
 * may have partially modified dst: never expose a partially restored world. */
uint8_t GnDeltaApply(uint8_t *dst,const uint8_t *encoded,uint8_t size);
/* Keep ordering identical to the previous complete mutable-state snapshot.
 * Caller validates block < GN_SNAPSHOT_BLOCKS before accessing SPI RAM. */
uint32_t GnSnapshotAddress(uint8_t block);
#endif
