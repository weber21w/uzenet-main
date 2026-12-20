#ifndef STORAGE_SCRATCH_H
#define STORAGE_SCRATCH_H
#include <uzebox.h>
/* Compatibility hooks for the extracted UzeSpy updater. No radio is running. */
void Radio_Init(u8 banks);
void Radio_ServiceAudio(void);
void Radio_RequestFavorites(void);
u8 Radio_SuspendForUpdater(void);
u8 *Radio_GetScratch(void);
#endif
