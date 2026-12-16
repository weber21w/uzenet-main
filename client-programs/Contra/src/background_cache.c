/* Resident tile IDs for the 24-column circular Jungle window.
 * Link after the aligned mixer buffers to avoid another SRAM alignment gap.
 * GPL-3.0-or-later. */
#include <stdint.h>
uint8_t background_cache[7*24];
