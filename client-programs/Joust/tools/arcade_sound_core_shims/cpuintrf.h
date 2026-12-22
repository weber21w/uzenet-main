#ifndef SHIM_CPU_H
#define SHIM_CPU_H
#include "osd_cpu.h"
#define INLINE inline
#define HAS_M6801 0
#define HAS_M6802 0
#define HAS_M6803 0
#define HAS_M6808 0
#define HAS_HD63701 0
#define HAS_NSC8105 0
#define CLEAR_LINE 0
#define ASSERT_LINE 1
#define IRQ_LINE_NMI 127
#define REG_PC -1
#define REG_SP -2
#define REG_PREVIOUSPC -3
#define REG_SP_CONTENTS -4
#define CPU_INFO_REG 0
#define CPU_INFO_FLAGS 128
#define CPU_INFO_NAME 129
#define CPU_INFO_FAMILY 130
#define CPU_INFO_VERSION 131
#define CPU_INFO_FILE 132
#define CPU_INFO_CREDITS 133
#define CPU_INFO_REG_LAYOUT 134
#define CPU_INFO_WIN_LAYOUT 135
#define READ_HANDLER(name) int name(int offset)
#define WRITE_HANDLER(name) void name(int offset,int data)
#define change_pc16(x) ((void)0)
#define cpu_getactivecpu() 0
#define cpu_get_pc() m6800_get_reg(1)
#define activecpu_get_pc() m6800_get_reg(1)
#define RETRO_LOG_DEBUG 0
#define LOGPRE ""
void log_cb(int,const char*,...);
int cpu_readmem16(unsigned);void cpu_writemem16(unsigned,unsigned);
#define cpu_readop cpu_readmem16
#define cpu_readop_arg cpu_readmem16
#define cpu_readport16(x) 0
#define cpu_writeport16(x,y) ((void)0)
#endif
