#ifndef MEGALEMMINGS_CONFIG_H
#define MEGALEMMINGS_CONFIG_H

/* Pass 34 deliberately returns to the fully resident Pass-25 world model.
 * Every byte needed during gameplay is reconstructed into the 128 KiB SPI RAM
 * before the loading screen retires. There are no level-art or music SD reads
 * once gameplay begins. */
#define MEGALEMMINGS_DEPENDENCY_OFFSET 61952UL

#define UL_WORLD_WIDTH           608
#define UL_WORLD_HEIGHT          200
#define UL_WORLD_MAX_WIDTH       UL_WORLD_WIDTH
#define UL_WORLD_MAX_HEIGHT      UL_WORLD_HEIGHT
#define UL_SCREEN_WIDTH           96
#define UL_SCREEN_HEIGHT          64
#define UL_HUD_INPUT_ROWS          0u
#define UL_CURSOR_HEIGHT          UL_SCREEN_HEIGHT
#define UL_WORLD_STRIDE          (UL_WORLD_WIDTH/2)
/* AVR int is 16-bit. Force this product to 32-bit at the first multiply:
 * 304 * 200 = 60,800 exceeds signed and unsigned 16-bit intermediate range
 * once later Bank-1 addresses are added. Keeping WIDTH/STRIDE themselves
 * 16-bit avoids making ordinary runtime coordinate math unnecessarily 32-bit. */
#define UL_WORLD_PIXELS_BYTES    ((unsigned long)UL_WORLD_STRIDE*(unsigned long)UL_WORLD_HEIGHT)

/* Collision maps use a fixed 76 x 25 grid of 8x8 tiles. Solid and steel need
 * eight bytes per tile; the combined hazard/exit trigger plane uses sixteen
 * bytes per tile (2 bpp). The tile layout keeps Pass-30's small 10-byte solid
 * probe while retaining Pass-25's completely resident timing. */
#define UL_WORLD_TILES_X         (UL_WORLD_WIDTH/8)
#define UL_WORLD_TILES_Y         (UL_WORLD_HEIGHT/8)
#define UL_WORLD_TILE_COUNT      (UL_WORLD_TILES_X*UL_WORLD_TILES_Y)
#define UL_SOLID_BYTES           (UL_WORLD_TILE_COUNT*8)
#define UL_TRIGGER_BYTES         (UL_WORLD_TILE_COUNT*16u)

/* Bank 1: complete 608x200 4bpp visual world, then the complete current song.
 * 60,800 + 2,600 = 63,400 bytes, leaving 2,136 bytes unused. */
#define UL_WORLD_PIXELS_BANK      1u
#define UL_WORLD_PIXELS_ADDR      0x0000u
#define UL_MUSIC_CACHE_BANK       1u
#define UL_MUSIC_CACHE_ADDR       (UL_WORLD_PIXELS_ADDR+UL_WORLD_PIXELS_BYTES)
#define UL_MUSIC_CACHE_BYTES      2600u
#define UL_LINK_STORE_BANK        1u
#define UL_LINK_STORE_ADDR        (UL_MUSIC_CACHE_ADDR+UL_MUSIC_CACHE_BYTES)
#define UL_LINK_STORE_BYTES       64u

/* Pass 37 builds a one-bit-per-8x8-tile trigger occupancy plane while the
 * level is loading. Empty terrain can therefore reject exit/hazard probes
 * without touching the much larger resident 2bpp trigger plane. */
#define UL_TRIGGER_OCC_BYTES      ((UL_WORLD_TILE_COUNT+7u)/8u)
#define UL_TRIGGER_OCC_BANK       1u
#define UL_TRIGGER_OCC_ADDR       (UL_LINK_STORE_ADDR+UL_LINK_STORE_BYTES)

/* Pass 71 reserves 768 bytes in the Bank-1 tail for the triggered-flinger
 * spatial hash. The remaining camera-local hazard cache uses a compact row
 * stream: one run-count byte for each of 64 screen rows followed by 2-byte
 * {x/type,len} records. Y is therefore implicit and dense hazard views no
 * longer need the old 256-run static-art fallback. 497 records fit beside the
 * hash; the worst shipped viewport (100 Ways to Die) uses 470. */
#define UL_FLINGER_HASH_BANK       1u
#define UL_FLINGER_HASH_ADDR       (UL_TRIGGER_OCC_ADDR+UL_TRIGGER_OCC_BYTES)
#define UL_FLINGER_HASH_BYTES      768u
#define UL_FLINGER_HASH_SLOTS      256u
#define UL_HAZARD_ANIM_BANK        1u
#define UL_HAZARD_ANIM_ADDR        (UL_FLINGER_HASH_ADDR+UL_FLINGER_HASH_BYTES)
#define UL_HAZARD_ANIM_BYTES       (65536UL-(unsigned long)UL_HAZARD_ANIM_ADDR)
#define UL_HAZARD_ANIM_HEADER        7u
#define UL_HAZARD_ANIM_ROW_BYTES    UL_SCREEN_HEIGHT
#define UL_HAZARD_ANIM_MAX_RUNS    497u

/* Pass 42 selector cache. During level selection the resident gameplay world
 * is not needed, so the 258-byte UZLP directory entries are staged in SPI RAM.
 * Keep Bank 0 bytes 0x0000..0x0BFF untouched because the video mode owns that
 * 3 KiB repeat framebuffer even on menus. The cache fills the rest of Bank 0
 * first and then continues at Bank 1 address zero. It is invalidated before a
 * gameplay world is reconstructed. */
#define UL_SELECTOR_CACHE_BANK0       0u
#define UL_SELECTOR_CACHE_ADDR0       0x0C00u
#define UL_SELECTOR_CACHE_BANK0_BYTES (65536UL-(unsigned long)UL_SELECTOR_CACHE_ADDR0)
#define UL_SELECTOR_CACHE_BANK1       1u
#define UL_SELECTOR_CACHE_ADDR1       0x0000u
#define UL_SELECTOR_CACHE_CAPACITY    (UL_SELECTOR_CACHE_BANK0_BYTES+65536UL)

/* Bank 0: 3 KiB repeat framebuffer, resident solid/steel/trigger maps, compact
 * gadget records, then the 60 full lemming states at the top of the bank. */
#define UL_WORLD_SOLID_BANK       0u
#define UL_WORLD_SOLID_ADDR       0x0C00u
#define UL_WORLD_STEEL_BANK       0u
#define UL_WORLD_STEEL_ADDR       (UL_WORLD_SOLID_ADDR+UL_SOLID_BYTES)
#define UL_WORLD_TRIGGER_BANK     0u
#define UL_WORLD_TRIGGER_ADDR     (UL_WORLD_STEEL_ADDR+UL_SOLID_BYTES)
#define UL_GADGET_DATA_BANK       0u
#define UL_GADGET_DATA_ADDR       (UL_WORLD_TRIGGER_ADDR+UL_TRIGGER_BYTES)
#define UL_GADGET_DATA_BYTES      256u
#define UL_LEM_STATE_BANK         0u
#define UL_LEM_STATE_ADDR         0xFDA8
/* Pass 58/59: verified solution events occupy the otherwise-unused Bank-0
 * gap between resident gadget data and lemming state. */
#define UL_REPLAY_CACHE_BANK      0u
#define UL_REPLAY_CACHE_ADDR      (UL_GADGET_DATA_ADDR+UL_GADGET_DATA_BYTES)
#define UL_REPLAY_CACHE_BYTES     (UL_LEM_STATE_ADDR-UL_REPLAY_CACHE_ADDR)

/* Compile-time overlap guards. */
typedef char MegaLemmingsBank0MapsFit[(UL_GADGET_DATA_ADDR+UL_GADGET_DATA_BYTES<=UL_LEM_STATE_ADDR)?1:-1];
typedef char MegaLemmingsReplayCacheFit[(UL_REPLAY_CACHE_BYTES>=808u)?1:-1];
typedef char MegaLemmingsBank1SongFit[(UL_TRIGGER_OCC_ADDR+UL_TRIGGER_OCC_BYTES<=65536UL)?1:-1];
typedef char MegaLemmingsFlingerHashFit[(UL_FLINGER_HASH_ADDR+UL_FLINGER_HASH_BYTES<=65536UL)?1:-1];
typedef char MegaLemmingsHazardAnimFit[(UL_HAZARD_ANIM_ADDR+UL_HAZARD_ANIM_HEADER+UL_HAZARD_ANIM_ROW_BYTES+UL_HAZARD_ANIM_MAX_RUNS*2UL<=65536UL)?1:-1];

#define UL_MAX_LEMS               60
#define UL_PHYSICS_DIV             4
#define UL_WALK_STEP_UP            6
#define UL_WALK_STEP_DOWN          3
#define UL_FALL_INITIAL            4 /* Lix hi-res speed; tickFaller halves cumulatively */
#define UL_FALL_TERMINAL           8 /* Lix hi-res terminal speed */
#define UL_SAFE_FALL             126
#define UL_FLOATER_OPEN_FALL      60
#define UL_FLOATER_TERMINAL        4
#define UL_LANDER_TICKS             2 /* Lix Lander frames 0,1 then Walker */
#define UL_BUILDER_STEPS          12
#define UL_PLATFORMER_STEPS       12
#define UL_BATTER_WINDUP           3
#define UL_BOMBER_TICKS           75
#define UL_HAZARD_DEATH_TICKS      8
#define UL_CAMERA_EDGE             5

#define UL_STORAGE_CAMERA_X_MAX   (UL_WORLD_WIDTH-UL_SCREEN_WIDTH)
#define UL_STORAGE_CAMERA_Y_MAX   (UL_WORLD_HEIGHT-UL_SCREEN_HEIGHT)

#endif
