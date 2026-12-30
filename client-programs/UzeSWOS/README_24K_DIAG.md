# Pass 24K first-write trap

Pass 24J EEPROM proved that Stage 1 starts with TeamDb state 0x00 but later reaches
state 0x07. Stage 1 never intentionally initializes TeamDb, so any nonzero ready
byte is corruption. Once those bytes become nonzero, the normal renderer can
mistake uninitialized SPI RAM for pitch/sprite assets, explaining the missing
field, sprite fragments and harsh audio.

24K prevents that secondary cascade and traps the *first* readiness-byte change.

Build:

    make clean && make UZESWOS_ASSET_STAGE=1

Let it run/freeze, then dump EEPROM. No SELECT recovery boot is required.

Diagnostic EEPROM:

- 0x07C0: checkpoint where the first nonzero TeamDb byte was detected
- 0x07C1: raw `packReady`
- 0x07C2: raw `matchReady`
- 0x07C3: raw `pitchReady`
- 0x07C4..0x07C5: stack pointer at detection
- 0x07FF: same checkpoint code

Outer checkpoints:

- 0x60 after `SWOS_Init()`
- 0x61 after initial `SWOS_Draw()`
- 0x62 after initial `updateDisplay()`
- 0x63 after initial framebuffer handoff
- 0x64 after first VSYNC
- 0x65 after first `Input_Poll()`
- 0x66 immediately before first `SWOS_Tick30()`

First-tick checkpoints:

- 0x70 tick entry
- 0x71 after tick counter / pause handling
- 0x72 after injury timers
- 0x73 after goal-net timer
- 0x74 after match-break handler
- 0x75 after match clock/period handling
- 0x76 after goal-sequence handler
- 0x77 after card handler
- 0x78 after substitution handler
- 0x79 after management handler
- 0x7A after pending-substitution check
- 0x7B after restart handler

Because the first post-init tick begins in kickoff restart state, it normally
returns from `handleRestart()`. Thus 0x70..0x7B covers the complete first-tick
path observed in Pass 24J.

For Stage 1 only, pitch and player rendering are hard-compiled to a flat field
and simple framebuffer markers. They do not consult TeamDb ready flags at all.
This keeps accidental flag corruption from turning into SPI reads before the
trap records the actual first-write location.
