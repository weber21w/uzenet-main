#pragma once
/* Shared campaign SPI layout. Archive targets and their consumers must agree;
   old archive families are rejected when these addresses change. No external
   runtime data files are introduced by these reservations. */
#define MM_AUDIO_PULSE_PITCH_BASE 0x0000u
#define MM_AUDIO_TRI_PITCH_BASE 0x1000u
#define MM_AUDIO_PITCH_TABLE_BYTES 4096u
#define MM_ENEMY_ASSETS_SPI_BASE 0x2000u
#define MM_ENEMY_ASSETS_SPI_BYTES 9472u
typedef char mm_enemy_before_archive_targets[MM_ENEMY_ASSETS_SPI_BASE+MM_ENEMY_ASSETS_SPI_BYTES<=0x4500u?1:-1];
typedef char mm_pitch_before_archive_targets[MM_AUDIO_TRI_PITCH_BASE+MM_AUDIO_PITCH_TABLE_BYTES<=0x4500u?1:-1];
#define MM_AUDIO_MUSIC_BASE 0xb800u
#define MM_AUDIO_MUSIC_BYTES 3169u
#define MM_AUDIO_AUX_BASE 0xa980u
#define MM_AUDIO_AUX_BYTES 581u
#define MM_AUDIO_TABLE_BASE 0xa9c1u
#define MM_AUDIO_TABLE_BYTES 516u
#define MM_WORLD_DATA_BASE 0xac00u
#ifdef MM_WORLD_BANNER_ART
#define MM_WORLD_DATA_BYTES 1024u
#else
#define MM_WORLD_DATA_BYTES 512u
#endif

/* Local storage: two block banks and a confirmed image. Versioned network
   storage: eleven immutable images plus smaller reference-based history. */
#define MM_ACTOR_BANK_BASE 0xc9c0u
#define MM_ACTOR_BANK_STRIDE 192u
#define MM_ACTOR_BANK_COUNT 3u
#define MM_BLACK_WORLD_BANK_STRIDE 224u
#ifdef MM_WORLD_BLACK
#ifndef MM_MARKER_CACHE
#error Black actor banks require the relocated marker-cache layout
#endif
#define MM_WORLD_BANK_STRIDE MM_BLACK_WORLD_BANK_STRIDE
#else
#define MM_WORLD_BANK_STRIDE 208u
#endif
#define MM_WORLD_VERSION_BANKS 11u
#define MM_TERRAIN_COPY_BASE 0x1c000UL
/* Runtime reservations remain occupied even between immutable source assets. */
#define MM_QUAD_STAGE_BASE 0x1e000UL
#define MM_QUAD_STAGE_RESERVED_BYTES 1568u
#define MM_CORE_STAGE_BASE 0xd360UL
#define MM_CORE_STAGE_RESERVED_BYTES 136u
#define MM_MARKER_CACHE_BASE 0x1ac00UL
#define MM_MARKER_CACHE_BYTES 5120u
/* Optional staged Practice foreground. The cold archive validator must prove
   that course's quad sources end before this interval. Other courses may
   reuse it only while the Practice stage is inactive. */
#define MM_OVERLAY_STAGE_BASE (MM_MARKER_CACHE_BASE-1536UL)
#define MM_OVERLAY_STAGE_BYTES (44u*32u)
typedef char mm_spi_stage_before_marker_cache[
    MM_OVERLAY_STAGE_BASE>=0xe000UL && MM_OVERLAY_STAGE_BASE+MM_OVERLAY_STAGE_BYTES<=MM_MARKER_CACHE_BASE?1:-1];
typedef char mm_spi_stage_single_bank[
    (MM_OVERLAY_STAGE_BASE>>16)==((MM_OVERLAY_STAGE_BASE+MM_OVERLAY_STAGE_BYTES-1)>>16)?1:-1];
#ifdef MM_MARKER_CACHE
#define MM_MARKER_DATA_BASE MM_MARKER_CACHE_BASE
#define MM_MARKER_DATA_BYTES MM_MARKER_CACHE_BYTES
#else
#define MM_MARKER_DATA_BASE 0xd2b0u
#define MM_MARKER_DATA_BYTES 1032u
#endif
#define MM_WORLD_HISTORY_BASE 0xd800UL
#define MM_WORLD_HISTORY_STRIDE 256u

#define MM_HISTORY_REGION_BASE 0xd000UL
#define MM_HISTORY_RECORD_STRIDE 512u
#define MM_HISTORY_RECORD_SLOTS 8u

typedef char mm_spi_audio_ends_before_music[
    MM_AUDIO_AUX_BASE+MM_AUDIO_AUX_BYTES<=MM_WORLD_DATA_BASE?1:-1];
typedef char mm_spi_world_data_ends_before_music[
    MM_WORLD_DATA_BASE+MM_WORLD_DATA_BYTES<=MM_AUDIO_MUSIC_BASE?1:-1];
typedef char mm_spi_music_ends_before_sprites[
    MM_AUDIO_MUSIC_BASE+MM_AUDIO_MUSIC_BYTES<=0xc500u?1:-1];
typedef char mm_spi_actor_images_fit[
    MM_ACTOR_BANK_BASE+MM_WORLD_BANK_STRIDE*MM_ACTOR_BANK_COUNT<=MM_HISTORY_REGION_BASE?1:-1];
typedef char mm_spi_history_ends_before_graphics[
    MM_HISTORY_REGION_BASE+MM_HISTORY_RECORD_STRIDE*MM_HISTORY_RECORD_SLOTS<=0xe000UL?1:-1];
typedef char mm_spi_versioned_world_fits[
    MM_ACTOR_BANK_BASE+MM_WORLD_BANK_STRIDE*MM_WORLD_VERSION_BANKS<=MM_WORLD_HISTORY_BASE?1:-1];
#ifndef MM_MARKER_CACHE
typedef char mm_spi_markers_after_versioned_world[
    MM_ACTOR_BANK_BASE+MM_WORLD_BANK_STRIDE*MM_WORLD_VERSION_BANKS<=MM_MARKER_DATA_BASE?1:-1];
typedef char mm_spi_markers_before_history[
    MM_MARKER_DATA_BASE+MM_MARKER_DATA_BYTES<=MM_WORLD_HISTORY_BASE?1:-1];
#else
/* Practice source graphics end below this course-specific reservation.
   Other courses may reuse it while no Practice cache is active. */
typedef char mm_spi_marker_cache_before_terrain_copy[
    MM_MARKER_DATA_BASE>=0xe000UL && MM_MARKER_DATA_BASE+MM_MARKER_DATA_BYTES<=MM_TERRAIN_COPY_BASE?1:-1];
#endif
typedef char mm_spi_versioned_history_fits[
    MM_WORLD_HISTORY_BASE+MM_WORLD_HISTORY_STRIDE*MM_HISTORY_RECORD_SLOTS<=0xe000UL?1:-1];
