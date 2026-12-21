#ifndef MEGABOMBER_ADPCM_CACHE_IDS_H
#define MEGABOMBER_ADPCM_CACHE_IDS_H

/* SPI-RAM residency bits passed through the cross-ROM resume mailbox. */
#define MB_ADPCM_CACHE_MENU 0x01U
#define MB_ADPCM_CACHE_GAME 0x02U
/* Experimental ADPCM4 current-theme handoff bit. Both themes are resident;
 * this preserves which one should play after a child-ROM chainload. */
#define MB_ADPCM_CACHE_THEME_EXTREME 0x04U

#endif
