#ifndef BENCH_ROM_H
#define BENCH_ROM_H
#include "uzebox.h"
u8 BenchFlashBeginLong(u32 address,u32 bytes);
u8 BenchStubStart(u8 *buffer);
u8 BenchReadStart(u32 address,u32 bytes);
u8 BenchReadPacket(u8 *buffer,u16 bytes);
void BenchReadAck(u32 bytes);
u8 BenchFlashDigest(u32 address,u32 bytes,u8 digest[16]);
#endif
