#pragma once
/* Version 1, 48-byte caller-owned deterministic APU status/counter state.
 * Hardware constants/behavior: pinned Mesen2 ApuLengthCounter/ApuFrameCounter.
 * See data/reference-apu/sources.json and PORTING.md. No waveform synthesis.
 */
#define SPY_APU_REGISTERS 0
#define SPY_APU_ENABLED 20
#define SPY_APU_IRQ 21
#define SPY_APU_LENGTHS 22
#define SPY_APU_RELOADS 26
#define SPY_APU_PREVIOUS 30
#define SPY_APU_HALT 34
#define SPY_APU_NEW_HALT 35
#define SPY_APU_PHASE 36
#define SPY_APU_STEP 38
#define SPY_APU_IRQ_CLEAR_DELAY 39
#define SPY_APU_MODE 40
#define SPY_APU_INHIBIT 41
#define SPY_APU_WRITE_VALUE 42
#define SPY_APU_WRITE_DELAY 43
#define SPY_APU_BLOCK_CLOCK 44
#define SPY_APU_PARITY 45
#define SPY_APU_STATE_BYTES 48
