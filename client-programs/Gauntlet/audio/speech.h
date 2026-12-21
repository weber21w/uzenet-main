#pragma once
#include <uzebox.h>
extern volatile u8 SpeechEnabled,SpeechPacked,SpeechLast;
extern volatile u16 SpeechPosition;
/* 0: food, 1: death, 2: class-specific hurt. */
void SpeechStart(u8 cue);
void SpeechPause(u8 paused);
