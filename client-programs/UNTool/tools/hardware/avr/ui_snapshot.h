#ifndef BENCH_UI_SNAPSHOT_H
#define BENCH_UI_SNAPSHOT_H
#include "uzebox.h"
void BenchStart(void);
void BenchSnapshot(void) __attribute__((noreturn));
u16 BenchConfirm(void);
u16 BenchCancelAB(void);
u8 BenchHelpDisabled(void);
#endif
