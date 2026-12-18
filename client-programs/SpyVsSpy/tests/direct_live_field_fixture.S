/* Reuse the qualified field timing fixture, substituting native live-input
 * construction for its host-supplied raw row/maps and repeated BG upload.
 * The adapter is compiled separately so the actual producer uses SDK SPI.
 */
#define SpiRamReadInto spy_direct_live_read
#define SpiRamWriteFrom spy_direct_live_write
#include "direct_field_fixture.S"
