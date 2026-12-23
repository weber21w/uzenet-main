#ifndef MEGABOMBER_BUNDLE_H
#define MEGABOMBER_BUNDLE_H

/* Composite .UZE layout.
 *
 * Both release editions use the same dedicated Mode-1 BASE/title ROM as the
 * top-level UZE.  MAP0..28 all live in the dependency behind it.  The MIDI
 * BASE preloads only the common 128K asset cache; the EX BASE additionally
 * preloads the 4 MiB ADPCM image.  Every bootable record is one 60 KiB
 * program slot plus its 512-byte header.
 */
#define MB_BUNDLE_SECTOR_BYTES       512U
#define MB_BUNDLE_ROM_PAYLOAD_BYTES  61440UL /* 60 KiB AVR program slot */
#define MB_BUNDLE_ROM_HEADER_BYTES     512U  /* one UZE header per bootable record */
#define MB_BUNDLE_ROM_SECTORS        121U   /* (512 + 61440) / 512 */
#define MB_BUNDLE_ROM_RECORD_BYTES   ((u32)MB_BUNDLE_ROM_SECTORS*MB_BUNDLE_SECTOR_BYTES)
#define MB_BUNDLE_MAP_COUNT          29U
#ifdef MEGABOMBER_BASE_PARENT
#define MB_BUNDLE_MAP_RECORD_BASE     1U   /* record 0 is the dedicated BASE ROM */
#else
#define MB_BUNDLE_MAP_RECORD_BASE     0U   /* legacy/debug layout only */
#endif
#define MB_BUNDLE_TOTAL_ROM_RECORDS  (MB_BUNDLE_MAP_RECORD_BASE+MB_BUNDLE_MAP_COUNT)
#define MB_BUNDLE_ASSET_SECTOR       (MB_BUNDLE_ROM_SECTORS*MB_BUNDLE_TOTAL_ROM_RECORDS)

/* Low SPI RAM mirrors the asset tail exactly:
 *   0x0000..0x8fff  MUSIC.DAT slot (72 sectors / 36K)
 *   0x9000..0x1b1ff 29 preview slots, 2560 bytes each
 *   0x1b200..0x1bbff TROPHY.DAT/title asset slot (5 sectors)
 *   0x1bc00..0x1c7ff SETUP.DAT slot (6 sectors):
 *       0x1bc00..0x1be93 30x22 fixed setup VRAM (660 bytes)
 *       0x1be94..0x1c693 32 pre-expanded 8bpp font tiles (2048 bytes)
 *       0x1c694..0x1c7ff padding
 * The common cache therefore spans SPI banks 0 and 1 but still fits in 128 KiB.
 */
#define MB_BUNDLE_MUSIC_SECTORS      72U
#define MB_BUNDLE_PREVIEW_SECTORS     5U
#define MB_BUNDLE_PREVIEW_COUNT      29U
#define MB_BUNDLE_TROPHY_SECTORS      5U
#define MB_BUNDLE_SETUP_SECTORS       6U
#define MB_BUNDLE_ASSET_SECTORS \
   (MB_BUNDLE_MUSIC_SECTORS + \
    (MB_BUNDLE_PREVIEW_COUNT*MB_BUNDLE_PREVIEW_SECTORS) + \
    MB_BUNDLE_TROPHY_SECTORS + MB_BUNDLE_SETUP_SECTORS)
#define MB_BUNDLE_ASSET_BYTES        ((u32)MB_BUNDLE_ASSET_SECTORS*MB_BUNDLE_SECTOR_BYTES)
#define MB_BUNDLE_ADPCM_SECTOR       (MB_BUNDLE_ASSET_SECTOR+MB_BUNDLE_ASSET_SECTORS)
#define MB_BUNDLE_ADPCM_SPI_BANK     2U

#define MB_BUNDLE_MUSIC_SPI_BASE      0U
#define MB_BUNDLE_PREVIEW_SPI_BASE   ((u32)MB_BUNDLE_MUSIC_SECTORS*MB_BUNDLE_SECTOR_BYTES)
#define MB_BUNDLE_PREVIEW_SLOT_SIZE  ((u32)MB_BUNDLE_PREVIEW_SECTORS*MB_BUNDLE_SECTOR_BYTES)
#define MB_BUNDLE_TROPHY_SPI_BASE \
   (MB_BUNDLE_PREVIEW_SPI_BASE + (MB_BUNDLE_PREVIEW_COUNT*MB_BUNDLE_PREVIEW_SLOT_SIZE))
#define MB_BUNDLE_TROPHY_DATA_BYTES 2496U
#define MB_BUNDLE_SETUP_SPI_BASE \
   (MB_BUNDLE_TROPHY_SPI_BASE + ((u32)MB_BUNDLE_TROPHY_SECTORS*MB_BUNDLE_SECTOR_BYTES))
#define MB_BUNDLE_SETUP_VRAM_BYTES   660U
#define MB_BUNDLE_FONT_GLYPHS          32U
#define MB_BUNDLE_FONT_TILE_BYTES      64U
#define MB_BUNDLE_FONT_BYTES         (MB_BUNDLE_FONT_GLYPHS*MB_BUNDLE_FONT_TILE_BYTES)
#define MB_BUNDLE_FONT_SPI_BASE      (MB_BUNDLE_SETUP_SPI_BASE+MB_BUNDLE_SETUP_VRAM_BYTES)
#define MB_BUNDLE_SETUP_DATA_BYTES   (MB_BUNDLE_SETUP_VRAM_BYTES+MB_BUNDLE_FONT_BYTES)
#define MB_BUNDLE_ASSET_SIG_ADDR (MB_BUNDLE_TROPHY_SPI_BASE+MB_BUNDLE_TROPHY_DATA_BYTES)

/* MIDI packed sprite art is cached once by the resident map loader. It fits
 * above the common assets/FAT/mailboxes, below the warm-resume record. */
#define MB_MIDI_SPRITE_BANK 1U
#define MB_MIDI_SPRITE_BASE 0xD100U
#define MB_MIDI_SPRITE_MAX_SECTORS 15U
#define MB_MIDI_SPRITE_END (0x1D100UL+MB_MIDI_SPRITE_MAX_SECTORS*512UL)
#if MB_MIDI_SPRITE_END > 0x1FFDDUL
#error MIDI sprite cache overlaps resume mailbox
#endif

/* Release editions: MIDI/128K, 4-bit ADPCM/4 MiB, and Coprocessor/128K. */
#ifdef MEGABOMBER_COPROC
#define MB_BUNDLE_FILE_8_3 "MGABMBCPUZE"
#define MB_BUNDLE_COPROC_SECTOR (MB_BUNDLE_ASSET_SECTOR+MB_BUNDLE_ASSET_SECTORS)
#elif defined(MEGABOMBER_ADPCM)
#define MB_BUNDLE_FILE_8_3 "MGABMB4XUZE"
#else
#define MB_BUNDLE_FILE_8_3 "MGABMBERUZE"
#endif

#endif
