#pragma once
/* Caller-owned previous presentation descriptor; SPI addresses are 24 bit,
 * little endian. Retain the old OAM and physical mirrored NTs until comparison
 * finishes. They are renderer history, separate from rollback source state.
 */
#define SPY_DIRTY_OLD_NT 0
#define SPY_DIRTY_OLD_OAM 3
#define SPY_DIRTY_OLD_CTRL 6
#define SPY_DIRTY_OLD_MASK 7
#define SPY_DIRTY_PREVIOUS_BYTES 8
#define SPY_DIRTY_WORKSPACE_BYTES 84
