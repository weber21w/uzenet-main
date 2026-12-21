/* Shared C/assembly contract for the original NES RAM image in SPI. */
#define NES_CACHE_SPI_BASE 97088
#if GAUNTLET_TAS_COMPAT
#define NES_CACHE_LINKS 0
#else
/* Rows reserve bytes 0..103 for sprite pixels, 104..159 for HUD. Starting
 * the 64-byte actor bands at 40 lets ten sprite cells leave them intact.
 * The apparent tail beyond 159 belongs to scrolling descriptors. */
#define NES_CACHE_LINKS 40
#endif
#define NES_CACHE_ZERO (512+NES_CACHE_LINKS)
#define NES_CACHE_HEADS (768+NES_CACHE_LINKS)
#define NES_CACHE_Y (1024+NES_CACHE_LINKS)
#define NES_CACHE_TIMERS (1536+NES_CACHE_LINKS)
