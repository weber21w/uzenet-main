#ifndef RIG_BENCHMARK_H
#define RIG_BENCHMARK_H
#include <stdint.h>
void RigBenchBegin(uint16_t divisor);
void RigBenchEnd(void);
uint32_t RigClock(void);
uint8_t RigBinaryUart(uint16_t sample_limit,uint8_t buffered);
uint8_t RigPolledAt(uint32_t timeout_ticks);
#endif
