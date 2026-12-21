/* Word-stream version only. Upper SPI holds one bounded room blob after
 * the atlas. The circular 3bpp viewport reuses the old panorama gap. */
#define FC_WORD_SCENE_BASE       209920
#define FC_WORD_WORLD_OFFSET     0
#define FC_WORD_INFO_OFFSET      3856
#define FC_WORD_LOOKUP_OFFSET    3888
#define FC_WORD_RAW_OFFSET       5936
#define FC_WORD_TILES_OFFSET     10032
#define FC_WORD_LUT_OFFSET       13104
#define FC_WORD_HASH_OFFSET      16176
#define FC_WORD_ACTORS_OFFSET    24368
#define FC_WORD_SCENE_BYTES      38192
#define FC_WORD_DYNAMIC_LIST     248112
#define FC_WORD_DYNAMIC_BYTES    1024
#define FC_WORD_PATCH_BASE       (FC_WORD_DYNAMIC_LIST+FC_WORD_DYNAMIC_BYTES)
#define FC_WORD_PATCH_BYTES      100
/* The former insertion list is now available for exact picture snapshots. */
#define FC_WORD_SNAPSHOT_BASE     FC_WORD_DYNAMIC_LIST
#define FC_WORD_SNAPSHOT_PREFIX   (FC_WORD_SNAPSHOT_BASE+512)
#define FC_WORD_PLAYER_SHOT_OFFSET 42
#define FC_WORD_SNAPSHOT_BYTES    60
#define FC_WORD_PATCH_MASKS       (FC_WORD_SNAPSHOT_PREFIX+FC_WORD_SNAPSHOT_BYTES)
#if FC_WORD_SNAPSHOT_BYTES > 64
#error Snapshot prefix overlaps comparison/patch scratch
#endif
#if 512+FC_WORD_SNAPSHOT_BYTES+128 > FC_WORD_DYNAMIC_BYTES
#error Picture snapshot exceeds its reserved SPI extent
#endif
#define FC_WORD_VIEW_BASE        16384
#define FC_WORD_VIEW_STRIDE      189
#define FC_WORD_VIEW_ROWS        200
#define FC_WORD_VIEW_BYTES       37800
#define FC_WORD_DIRTY_BASE       54184
#define FC_WORD_DIRTY_BYTES      100
#define FC_WORD_HASH_SLOTS       2048
#define FC_WORD_GENERATIONS      15
#define FC_WORD_SWEEP_SLOTS      137
#if FC_WORD_SWEEP_SLOTS*FC_WORD_GENERATIONS < FC_WORD_HASH_SLOTS
#error Dynamic hash sweep cannot expire every slot before generation reuse
#endif

#if FC_WORD_SCENE_BASE+FC_WORD_SCENE_BYTES > FC_WORD_DYNAMIC_LIST
#error Word room blob overlaps dynamic hash bookkeeping
#endif
#if FC_WORD_PATCH_BASE+FC_WORD_PATCH_BYTES > 262144
#error Word renderer exceeds 256K
#endif
#if FC_WORD_VIEW_BASE+FC_WORD_VIEW_BYTES > 80704
#error Word viewport overwrites native level state
#endif
#if FC_WORD_DIRTY_BASE < FC_WORD_VIEW_BASE+FC_WORD_VIEW_BYTES || FC_WORD_DIRTY_BASE+FC_WORD_DIRTY_BYTES > 80704
#error Dirty-cell bitmap overlaps the viewport or native level state
#endif

/* Runtime hero packets, invalidated at every dictionary reset. Separate from
 * scene/snapshot/patch storage; no cartridge asset or persistent SRAM. */
#define FC_WORD_HERO_CACHE_BASE 249344
#define FC_WORD_HERO_CACHE_SLOTS 64
#define FC_WORD_HERO_CACHE_KEYS (FC_WORD_HERO_CACHE_BASE+FC_WORD_HERO_CACHE_SLOTS)
#define FC_WORD_HERO_CACHE_DATA (FC_WORD_HERO_CACHE_KEYS+FC_WORD_HERO_CACHE_SLOTS*6)
#define FC_WORD_HERO_CACHE_END (FC_WORD_HERO_CACHE_DATA+FC_WORD_HERO_CACHE_SLOTS*144)
#if FC_WORD_HERO_CACHE_BASE < FC_WORD_PATCH_BASE+FC_WORD_PATCH_BYTES || FC_WORD_HERO_CACHE_END > 262144
#error Hero packets overlap renderer state or exceed 256K
#endif
