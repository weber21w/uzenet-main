#ifndef UNTOOL_RAM_PROBE_H
#define UNTOOL_RAM_PROBE_H
#include "uzebox.h"
/* Chip size in KiB, a power of two from 1 KiB through 16 MiB (16384): the
 * full 24-bit address range the SPI RAM commands can reach. Zero means the
 * read/write/address check failed, not proof of no chip. */
#define RAM_PROBE_MAX_KIB 16384u
u16 RamDetectKiB(void);
typedef struct {
    u32 address;
    u8 expected,actual,restore_failed;
} RamFailure;
enum { RAM_TEST_FAILED, RAM_TEST_OK, RAM_TEST_CANCELLED };
/* Tests 32 bytes per KiB, restoring and checking each saved block before
 * continuing, returning or calling progress. Progress (and so cancellation)
 * comes every block up to 128 KiB, then every kib/128 blocks, keeping a
 * 16 MiB test to about 128 screen updates. No interrupts are masked. */
u8 RamSampleTest(u16 kib,RamFailure* failure,u8 (*progress)(u16,u16));
u16 RamStatus(u8 row);
void RamTestRun(void);
#endif
