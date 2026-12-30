# Pass 24M: pre-collision AVR stack high-water trap

Pass 24L's EEPROM dump captured checkpoint `0x40` with `SP = 0x02F3`.
The initial layout snapshot had recorded `SP ~= 0x10E9`, `__bss_end =
__heap_start = 0x0F8C`.  The ready flags at `0x02FA..0x02FC` therefore are
not the origin of the corruption: the stack has already crossed nearly all of
upper SRAM before the TeamDb flags are damaged.

24M changes the diagnostic so normal checkpoints no longer write EEPROM.
Before `SWOS_Init()` it fills free SRAM from `__heap_start` through `0x10BF`
with `0xA5`.  Each checkpoint scans the canary from the bottom and reads the
live SP.  It freezes and writes EEPROM while there are still 96 bytes of
untouched SRAM above `.bss`, or immediately if TeamDb state changes first.
This captures transient interrupt/call-stack depth as well as the live SP.

Build the control path:

    make clean && make UZESWOS_ASSET_STAGE=1

When it freezes, save the 2 KiB EEPROM image.

## EEPROM trap layout

- `07C0`: failing checkpoint
- `07C1`: reason bits: bit0 TeamDb changed, bit1 canary gap < 96, bit2 live SP < heap+96
- `07C2-07C3`: live SP
- `07C4-07C5`: untouched canary gap in bytes
- `07C6`: previous safe checkpoint
- `07C7-07C8`: previous safe SP
- `07C9-07CA`: previous safe canary gap
- `07CB`: raw `packReady`
- `07CC`: raw `matchReady`
- `07CD`: raw `pitchReady`
- `07CE-07CF`: `__heap_start`
- `07D0-07D1`: `displayBuffer` address
- `07D2-07D3`: `hudVram` address
- `07D4-07D5`: `swosInput` address
- `07FF`: same failing checkpoint

Important initialization checkpoints include `0x37` after roster identity setup,
`0x3E` immediately before the `SWOS_ResetKickoff()` call, and `0x40` at the
start of `SWOS_ResetKickoff()`.  If `0x3E` is still safe but `0x40` traps, the
extra call/interrupt depth at that boundary is enough to exhaust SRAM.  If an
earlier checkpoint traps, its gap tells how close the stack already is to
`.bss` before kickoff initialization.
