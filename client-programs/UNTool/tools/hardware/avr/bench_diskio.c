/* Bench-only slower SPI and nonintrusive initialization trace. */
#include <stdint.h>
uint8_t bench_sd_trace[65];
static uint8_t trace_active;
static void BenchSdCommand(uint8_t cmd,uint8_t response){
 if(trace_active && bench_sd_trace[0]<32){
  uint8_t i=1+2*bench_sd_trace[0]++;
  bench_sd_trace[i]=cmd;bench_sd_trace[i+1]=response;
 }
}
#define disk_initialize BenchDiskInitialize
#include "bench_diskio_instrumented.inc"
#undef disk_initialize
u8 bench_sd_init_status;
DSTATUS disk_initialize(void){
 bench_sd_trace[0]=0;trace_active=1;
 DSTATUS status=BenchDiskInitialize();trace_active=0;bench_sd_init_status=status;
 /* F_CPU/8, retaining interrupt-driven video/UART service. */
 SPCR=_BV(SPE)|_BV(MSTR)|_BV(SPR0);SPSR=_BV(SPI2X);
 return status;
}
u8 EspSdBlockAddressed(void){return (CardType&CT_BLOCK)!=0;}
