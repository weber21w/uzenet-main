#pragma once
#include <uzebox.h>
void AudioBusWait(u16 cycles);
void AudioRead(u32 address,void *dst,u16 count);
void AudioWrite(u8 bank,u16 address,const void *src,u16 count);
void AudioBlit(u32 address,u8 *dst,u8 count);
