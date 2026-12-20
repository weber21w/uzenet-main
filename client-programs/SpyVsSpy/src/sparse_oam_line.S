/* Same verified compositor, with its only source-RAM dependency relocated to
 * a caller-owned 256-byte OAM window. NT/CHR/palette still reside in SPI.
 * This does not change source sprite admission, priority, opacity or pixels.
 */
#define SPY_RESIDENT_STATE_BASE (spy_sparse_oam-0x200)
#define spy_sparse_line spy_sparse_oam_line
#include "sparse_line.S"
