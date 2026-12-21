#ifndef MEGABOMBER_BOOTFS_H
#define MEGABOMBER_BOOTFS_H

#include <uzebox.h>
#include "bundle.h"

#ifdef MEGABOMBER_INTRO
#define MB_BOOTFS_COLD_API 1
#else
#define MB_BOOTFS_COLD_API 0
#endif

#define MB_RESUME_CACHE_ASSETS 0x80U

/* The handoff target byte stores the destination/source map. The high bit is
 * free for the current 0..28 roster and distinguishes normal gameplay from a
 * return to MAP0's frontend while preserving the populated SPI-RAM caches. */
#define MB_RESUME_TARGET_FRONTEND 0x80U
#define MB_RESUME_TARGET_VALID    0x20U
#define MB_RESUME_TARGET_SETUP    0x40U
#define MB_RESUME_TARGET_MAP_MASK 0x1fU
#define MB_RESUME_NONE            0U
#define MB_RESUME_GAME            1U
#define MB_RESUME_FRONTEND        2U
#define MB_RESUME_SETUP           3U
/* r[11] normally carries 0/1 network-active state.  Value 2 is a one-shot
 * BASE->MAP0 request to run the existing UzeNet connection flow, then enter
 * setup without ever reconstructing the old Mode-3 title. */
#define MB_RESUME_NET_CONNECT     2U

#define MB_BOOTFS_DIAG_OK              0U
#define MB_BOOTFS_DIAG_FS_INIT         1U
#define MB_BOOTFS_DIAG_SPIRAM          2U
#define MB_BOOTFS_DIAG_ASSET_LOAD      3U
#define MB_BOOTFS_DIAG_ASSET_VERIFY    4U
#define MB_BOOTFS_DIAG_ADPCM_CAPACITY  5U
#define MB_BOOTFS_DIAG_ADPCM_LOAD      6U
#define MB_BOOTFS_DIAG_ADPCM_VERIFY    7U
#define MB_BOOTFS_DIAG_NO_LOADER       9U

/* MAP0 keeps the exact resident FAT_Init() return in the diagnostic byte.
   Codes 1..7 are encoded as 0x11..0x17 so they remain distinct from the
   ordinary BootFs stage diagnostics without adding another SRAM byte. */
#define MB_BOOTFS_DIAG_FS_ERR_BASE     0x10U
#define MB_BOOTFS_DIAG_FS_ERR(code)    ((u8)(MB_BOOTFS_DIAG_FS_ERR_BASE+(code)))
#define MB_BOOTFS_DIAG_FS_ERR_CODE(d)  ((u8)((d)-MB_BOOTFS_DIAG_FS_ERR_BASE))
#define MB_BOOTFS_DIAG_IS_FS_ERR(d)    ((d)>MB_BOOTFS_DIAG_FS_ERR_BASE && (d)<=MB_BOOTFS_DIAG_FS_ERR_BASE+7U)

/* All release data lives inside the outer MGABMBER.UZE (MIDI/128K) or
 * MGABMB4X.UZE (4-bit music/4 MiB) file. The dependency is sector-aligned by packrom. */
#if MB_BOOTFS_COLD_API
u8 BootFsInit(void);
u8 BootFsReady(void);
u8 BootFsSpiProbeAttempted(void);
#endif
/* Cold-loader ROMs expose the detected size for diagnostics/loading only.
 * Child gameplay ROMs trust the title loader and never size-probe again. */
#if MB_BOOTFS_COLD_API
u8 BootFsSpiRamBanks(void);
#endif
u8 BootFsBundleAssetsReady(void);
#ifdef MB_DEBUG_EEPROM
u8 BootFsDebugSpiBanks(void);
#endif
#if MB_BOOTFS_COLD_API
u8 BootFsDiag(void);
#endif
u8 BootFsAdoptResumeCache(u8 cache_flags);
#if MB_BOOTFS_COLD_API
u8 BootFsLoadBundleAssets(void);
#ifdef MEGABOMBER_ADPCM
u8 BootFsAdpcmCapacityReady(void);
u8 BootFsLoadAdpcmSet(u32 source_offset,u32 bytes,u32 spi_base);
u8 BootFsVerifyAdpcmSet(u32 source_offset,u32 bytes,u32 spi_base);
#endif
#ifdef MEGABOMBER_INTRO
#define MB_INTRO_LOAD_BUSY  0U
#define MB_INTRO_LOAD_DONE  1U
#define MB_INTRO_LOAD_ERROR 2U
u8 BootFsIntroLoadBegin(void);
u8 BootFsIntroLoadStep(void);
#endif
#endif

/* Chainload one of the 29 fixed UZE records from the current edition's outer
 * UZE.  Each record is 121 sectors = 61,952 bytes: a 512-byte UZE header plus
 * a 60 KiB padded AVR program slot. Both editions use record 0 for the
 * dedicated BASE/title ROM, so MAP0 begins at record 1.
 * Success never returns. */
u8 BootFsBootBundle(u8 target_map);
/* Chainload outer-bundle record zero: the dedicated BASE/title ROM. */
u8 BootFsBootBase(void);
#ifdef MB_RESIDENT_MIDI
u8 BootFsBootMidiFrontend(void);
#endif

/* Cross-ROM handoff mailbox in the second 64K SPI-RAM bank.  All ROMs are
 * records in one release bundle, so the handoff is intentionally trust-based:
 * one valid/target byte plus gameplay/network state.  The title ROM has already
 * sized SPI RAM and verified the persistent caches before any child is entered. */
u8 BootFsResumeRead(u8 expected_map,u8 *gameopts,u8 *slots,u8 *teams,u8 *difficulty,u8 *adpcm_cache,u8 *source_map,
                    u8 *net_active,u8 *net_local_mask,u8 *net_seed);
void BootFsResumeWrite(u8 target_map,u8 gameopts,u8 slots,u8 teams,u8 difficulty,u8 adpcm_cache,
                       u8 net_active,u8 net_local_mask,u8 net_seed);
void BootFsResumeClear(void);

#endif
