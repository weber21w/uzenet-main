#ifndef AMOEBAX_ADPCM_H
#define AMOEBAX_ADPCM_H
#include <uzebox.h>
#ifndef AX_ADPCM
#define AX_ADPCM 0
#endif
#if AX_ADPCM
void AX_AdpcmInit(void);
void AX_AdpcmMusic(u8 track);
void AX_AdpcmWarning(u8 danger);
void AX_AdpcmFx(u8 id, u8 priority, u8 volume);
void AX_AdpcmSuspend(void);
void AX_AdpcmResume(void);
#else
#define AX_AdpcmSuspend() ((void)0)
#define AX_AdpcmResume() ((void)0)
#endif
#endif
