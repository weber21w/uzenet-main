#ifndef UNTOOL_RAM_PROBE_H
#define UNTOOL_RAM_PROBE_H
#include "uzebox.h"
/* Powers of two from 1 through 128 KiB; 256 means at least 256 KiB.
 * Zero means the read/write/address check failed, not proof of no chip. */
u16 RamDetectKiB(void);
typedef struct {
    u32 address;
    u8 expected,actual,restore_failed;
} RamFailure;
enum { RAM_TEST_FAILED, RAM_TEST_OK, RAM_TEST_CANCELLED };
/* Tests 32 bytes per KiB, restoring and checking each saved block before
 * continuing, returning or calling progress. No interrupts are masked. */
u8 RamSampleTest(u16 kib,RamFailure* failure,u8 (*progress)(u16,u16));
u16 RamStatus(u8 row);
void RamTestRun(void);
#endif
