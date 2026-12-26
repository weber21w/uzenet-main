/* Shared C/assembly contract for the original NES RAM image in SPI. */
#define NES_CACHE_SPI_BASE 97088
#if GAUNTLET_TAS_COMPAT
#define NES_CACHE_LINKS 0
#else
/* Rows have 40 sprite cache slots (bytes 0..159) now that HUD uses ROM tiles.
 * Upper 64-byte actor bands start at 96 (intact up to 24 sprite cells).
 * Lower 64-byte bands start at 32 (intact up to 8 sprite cells, prefix-reloaded
 * above 8): page 2 holds lobber ZP ($01f..$05e), pages 4/5 hold kinds ($400..$47f). */
#define NES_CACHE_LOW 32
#define NES_CACHE_LINKS 96
#define NES_CACHE_LOB (512+NES_CACHE_LOW)
#define NES_CACHE_KINDS (1024+NES_CACHE_LOW)
#endif
#define NES_CACHE_ZERO (512+NES_CACHE_LINKS)
#define NES_CACHE_HEADS (768+NES_CACHE_LINKS)
#define NES_CACHE_Y (1024+NES_CACHE_LINKS)
#define NES_CACHE_TIMERS (1536+NES_CACHE_LINKS)
