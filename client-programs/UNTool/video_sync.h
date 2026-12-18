#ifndef VIDEO_SYNC_H
#define VIDEO_SYNC_H
#include "uzebox.h"
#ifdef __AVR__
void VideoSyncBoot(void* sd) __attribute__((noreturn));
void VideoSyncSetRendering(u8 first,u8 lines);
void VideoSyncSetCallback(void (*callback)(void));
void VideoSyncSetPreCallback(void (*callback)(void));
#else
#define VideoSyncSetRendering SetRenderingParameters
#endif
#endif
