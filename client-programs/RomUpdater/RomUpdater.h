#ifndef UZESPY_ROM_UPDATER_H
#define UZESPY_ROM_UPDATER_H
#include <stdint.h>
#include <uzebox.h>
#define US_TUNNEL_ROMS 5u
#define US_ROM_MAX_ENTRIES 512u
#define US_ROM_STATE_UNKNOWN 0u
#define US_ROM_STATE_CURRENT 1u
#define US_ROM_STATE_UPDATE  2u
#define US_ROM_STATE_MISSING 3u
#define US_ROM_STATE_BADSIZE 4u
void RomUpdater_Init(u8 spi_banks);
/* Set while idle: 1000..40000 ROM bytes/sec; zero chooses 6000.
 * Caller must choose a rate its UART/video/buffering can actually sustain.
 * HTTPS is receiver-pulled; this setting controls preferred-server pacing. */
u8 RomUpdater_SetTransferRate(u32 bytes_per_second);
u16 RomUpdater_TransferRate(void);
void RomUpdater_Tick(void);
void RomUpdater_Refresh(void);
/* Non-fatal one-shot self build report/update check; also feeds server dashboard telemetry. */
u8 RomUpdater_CheckSelf(u32 local_build);
/* Repairs ordinary installs from UZRECOVR.UZE; large installs retain their
 * journal for network retry. Returns 1 when
 * a pending transaction was found (whether repaired or still needing attention). */
u8 RomUpdater_RecoverPending(void);
void RomUpdater_OnTunnelFrameSpi(u16 spi_src, u8 len);
void RomUpdater_MoveSelection(s8 delta);
void RomUpdater_ActivateSelection(void);
u8 RomUpdater_Available(void);
u8 RomUpdater_OwnsBank1(void);
u16 RomUpdater_Count(void);
u16 RomUpdater_Selected(void);
u8 RomUpdater_State(u16 index);
u8 RomUpdater_Progress(void);
void RomUpdater_CopyLabel(u16 index, char *dst, u8 cap);
void RomUpdater_CopyFilename(u16 index, char *dst, u8 cap);
void RomUpdater_CopyStatus(char *dst, u8 cap);
u8 RomUpdater_CatalogReady(void);
u32 RomUpdater_Size(u16 index);
void RomUpdater_Select(u16 index);
u8 RomUpdater_Pending(void);
#endif
