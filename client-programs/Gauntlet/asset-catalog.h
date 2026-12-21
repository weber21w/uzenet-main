#pragma once
/* Shared by AVR C, assembly, and the cartridge exporter. */
#ifdef __ASSEMBLER__
#define GAUNTLET_ASSET(key,index,name) .equ ASSET_##key,index
#include "assets.def"
#undef GAUNTLET_ASSET
#else
enum {
#define GAUNTLET_ASSET(key,index,name) ASSET_##key=index,
#include "assets.def"
#undef GAUNTLET_ASSET
};
#endif
#if GAUNTLET_FULL_COLOR || GAUNTLET_COLOR_WORDS
/* Experimental scene and persistent atlas use spare GAF2 directory records.
 * The normal eleven-file catalog and exporter stay unchanged. */
#define ASSET_FCLEVEL 12
#define ASSET_FCART 13
#define ASSET_COUNT 13
#else
#define ASSET_COUNT 11
#endif
