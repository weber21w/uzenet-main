#ifndef UZESPY_RADIO_H
#define UZESPY_RADIO_H

#include <stdint.h>
#include <uzebox.h>

#define US_TUNNEL_RADIO       1u
#define US_RADIO_BANK         1u
#define US_RADIO_SEARCH_MAX   48u
#define US_RADIO_ENTRY_BYTES  64u
#define US_RADIO_SEARCH_MAX_RESULTS 32u
#define US_RADIO_FAVORITE_MAX 16u

#define US_RADIO_LIST_SEARCH     0u
#define US_RADIO_LIST_FAVORITES  1u

void Radio_Init(u8 spi_banks);
void Radio_Tick(void);
void Radio_ServiceAudio(void);
void Radio_OnTunnelFrameSpi(u16 spi_src, u8 len);

u8 Radio_Available(void);
u8 Radio_IsPlaying(void);
u8 Radio_IsPaused(void);
u8 Radio_ListMode(void);
u8 Radio_ListCount(void);
u8 Radio_Selected(void);
u16 Radio_BufferedSamples(void);
u16 Radio_Underruns(void);
u16 Radio_Drops(void);

void Radio_RequestFavorites(void);
void Radio_SearchFromSpi(u8 bank, u16 base, u8 len);
void Radio_MoveSelection(s8 delta);
void Radio_ToggleList(void);
void Radio_ActivateSelection(void);
u8 Radio_AddSelectionToFavorites(void);
u8 Radio_DeleteSelectedFavorite(void);
void Radio_TogglePause(void);
void Radio_Stop(void);

/* Global ROM updater integration.  These are only used while the updater owns
 * SPI RAM bank 1 and normal Radio_Tick/Radio_ServiceAudio calls are suppressed. */
u8 Radio_SuspendForUpdater(void);
u8 *Radio_GetScratch(void);

void Radio_CopyStatus(char *dst, u8 cap);
void Radio_CopyMetadata(char *dst, u8 cap);
void Radio_CopyCurrent(char *dst, u8 cap);
void Radio_CopyEntry(u8 index, char *dst, u8 cap);

/* Stop acknowledgement without touching updater-owned bank 1. */
void Radio_OnSuspendedFrameSpi(u16 src,u8 len);

#endif
