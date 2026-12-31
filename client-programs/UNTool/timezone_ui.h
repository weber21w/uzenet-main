#ifndef TIMEZONE_UI_H
#define TIMEZONE_UI_H

#include "uzebox.h"

void TimezoneFormatOffset(s16 mins, char out[12]);
void TimezoneEtcName(s16 mins, char out[14]);
void TimezoneFormatLocal(const char *utc, s16 mins, char out[8]);
void TimezoneRun(void);

#endif
