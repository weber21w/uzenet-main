/* Full-color assets coexist with the normal lower-128K game image.
 * The old isolated probes retain their addresses unless explicitly enabled.
 * Canonical numeric definitions are also read by the Python asset tools. */
#ifndef FC_SPI_LAYOUT_H
#define FC_SPI_LAYOUT_H
#define FC_ATLAS_BASE             131072
#define FC_ATLAS_BYTES            78848
#define FC_BACKGROUNDS_BASE       209920
#define FC_BACKGROUNDS_BYTES      2048
#define FC_TERRAIN_LOOKUP_BASE     212000
#define FC_TERRAIN_LOOKUP_BYTES    2048
#define FC_RESIDENT_TABLE_BASE     214048
#define FC_RESIDENT_TABLE_BYTES    128
#define FC_WORLD_GRID_BASE        220000
#define FC_WORLD_GRID_BYTES       3840
#define FC_WORLD_SCENE_BYTES      3856
#define FC_MONSTER_COMMAND_BASE    224000
#define FC_MONSTER_COMMAND_BYTES   7680
#define FC_CAMERA_PACKET_BASE     240000
#define FC_CAMERA_PACKET_BYTES    775
#define FC_JOB_STREAM_BASE        241000
#define FC_JOB_STREAM_BYTES       2560
#define FC_PIECE_COMMAND_BASE     244000
#define FC_PIECE_COMMAND_BYTES    40
#define FC_CATALOG_TILES_BASE      248000
#define FC_CATALOG_TILES_BYTES     4096
#define FC_SPI_BYTES              262144
#define FC_REQUIRED_SPI_BANKS     (FC_SPI_BYTES / 65536)

#if FC_PRODUCTION_SPI
#define FC_HERO_ATLAS_BASE FC_ATLAS_BASE
#define FC_BACKGROUND_TILES_BASE FC_BACKGROUNDS_BASE
#define FC_UNALIGNED_COMMAND_BASE FC_PIECE_COMMAND_BASE
#else
#define FC_HERO_ATLAS_BASE 0
#define FC_BACKGROUND_TILES_BASE 131072
#define FC_UNALIGNED_COMMAND_BASE 243000
#endif

#if FC_ATLAS_BASE < 131072 || (FC_ATLAS_BASE & 65535)
#error Atlas must begin at a 64K boundary above the lower game image
#endif
#if FC_ATLAS_BASE + FC_ATLAS_BYTES > FC_BACKGROUNDS_BASE
#error Atlas overlaps background tile bank
#endif
#if FC_BACKGROUNDS_BASE + FC_BACKGROUNDS_BYTES > FC_TERRAIN_LOOKUP_BASE
#error Background tile bank overlaps terrain lookup
#endif
#if FC_TERRAIN_LOOKUP_BASE + FC_TERRAIN_LOOKUP_BYTES > FC_WORLD_GRID_BASE
#error Terrain lookup overlaps world grid
#endif
#if FC_RESIDENT_TABLE_BASE < FC_TERRAIN_LOOKUP_BASE + FC_TERRAIN_LOOKUP_BYTES || FC_RESIDENT_TABLE_BASE + FC_RESIDENT_TABLE_BYTES > FC_WORLD_GRID_BASE
#error Resident table overlaps native lookup or scene
#endif
#if FC_CATALOG_TILES_BASE < FC_PIECE_COMMAND_BASE + FC_PIECE_COMMAND_BYTES || FC_CATALOG_TILES_BASE + FC_CATALOG_TILES_BYTES > FC_SPI_BYTES
#error Catalog tiles overlap scratch or exceed 256K
#endif
#if ((FC_BACKGROUNDS_BASE & 65535) + FC_BACKGROUNDS_BYTES) > 65536
#error Background address helper requires one SPI bank
#endif
#if FC_WORLD_GRID_BASE + FC_WORLD_SCENE_BYTES > FC_MONSTER_COMMAND_BASE
#error Scene overlaps monster commands
#endif
#if FC_MONSTER_COMMAND_BASE + FC_MONSTER_COMMAND_BYTES > FC_CAMERA_PACKET_BASE
#error Monster commands overlap camera packet scratch
#endif
#if FC_CAMERA_PACKET_BASE + FC_CAMERA_PACKET_BYTES > FC_JOB_STREAM_BASE
#error Camera packet overlaps overlay commands
#endif
#if FC_JOB_STREAM_BASE + FC_JOB_STREAM_BYTES > FC_PIECE_COMMAND_BASE
#error Aligned commands overlap unaligned command scratch
#endif
#if FC_PIECE_COMMAND_BASE + FC_PIECE_COMMAND_BYTES > FC_SPI_BYTES
#error Full-color layout exceeds 256K SPI RAM
#endif
#endif
