#ifndef QBERT_VIDEO_H
#define QBERT_VIDEO_H
#include "Qbert.h"
void QbertVideoDrawScene(const char *status,u8 seat);
void QbertVideoInit(void);
void QbertVideoText(u8 x, u8 y, const char *text, u8 colour);
void QbertVideoTextFlash(u8 x, u8 y, const char *text, u8 colour);
void QbertVideoNumber(u8 x, u8 y, u16 value, u8 colour);
void QbertVideoStatus(const char *text, u8 seat);
void QbertVideoLogo(s16 x,s16 y);
#endif
