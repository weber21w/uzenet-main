#ifndef JNB_EDGE_CACHE_H
#define JNB_EDGE_CACHE_H
/* Bank-zero space after audio state and before the bank-one menu map.
 * Camera coarse X is 0..14; each pair contains 256 packed three-byte rows. */
#define JNB_EDGE_CACHE_BASE 0xd200
#define JNB_EDGE_CACHE_PAIRS 15
#define JNB_EDGE_CACHE_LINES 256
#define JNB_EDGE_CACHE_PAIR_BYTES 768
#define JNB_EDGE_CACHE_END (JNB_EDGE_CACHE_BASE+JNB_EDGE_CACHE_PAIRS*JNB_EDGE_CACHE_PAIR_BYTES)
#ifndef __ASSEMBLER__
#include <stdint.h>
void JnbBuildEdgeCache(uint8_t *scratch);
#endif
#endif
