# Pass 23 - Lix skills and direct-link multiplayer

Pass 23 is based on the hardware-working Pass 21 branch. It keeps the 60-entry
streamed lemming architecture and adds the remaining six assignable Lix skills,
a scrolling 14-skill HUD, and deterministic two-Uzebox link play.

## Assignable skills

MegaLemmings now exposes all 14 assignable Lix skills:

- Climber
- Floater
- Bomber
- Blocker
- Builder
- Basher
- Miner
- Digger
- Walker
- Jumper
- Runner
- Platformer
- Batter
- Cuber

Stunner and Burner are action/death states in Lix, not assignable HUD skills,
so they do not consume skill slots.

The six added actions are deliberately low-resolution adaptations:

- Walker turns an ordinary walker and cancels compatible active jobs.
- Jumper uses the existing compact ballistic/flinger state.
- Runner is permanent and performs walker motion twice per 15 Hz logic tick.
- Platformer lays a horizontal five-pixel support segment without gaining height.
- Batter has a short windup and launches a nearby lix in front of it, including blockers.
- Cuber requires ground, converts the lix into an 8x8 terrain block, and consumes the lix.

No new bytes were added to the 10-byte persistent `LemState`. Runner uses the
high bit of the existing timer byte; the other actions reuse existing state/work fields.

## HUD

The gameplay HUD remains eight physical skill positions wide. The logical skill
inventory is now 14 entries. When the selected skill is beyond the first eight,
the strip slides so the selected skill remains visible. RMB/B therefore cycles
through every skill present on the level without increasing HUD height or width.

Generated HUD graphics now contain 150 tiles = 9600 bytes of flash graphics.
Tile IDs remain 8-bit and comfortably below the 256-tile limit.

## Direct-link play

Title controls:

- A/Start: normal single-player selector
- X: LINK P1
- Y: LINK P2

Use one console as P1 and the other as P2. Both consoles run the full simulation;
only deterministic player commands cross UART0. Camera, cursor, selected skill,
and HUD view are local to each console.

The link protocol is deliberately small:

- 57.6 kbaud, 8N1, polled UART0 (no UART ISR)
- fixed 8-byte packets
- 16-bit 15 Hz logic tick
- player ID
- one gameplay command per player per logic tick
- assignment target/skill or release-rate/quit command
- XOR packet check byte and sync bytes

Packets are frozen/sent halfway between physics ticks, leaving about 33 ms for
the peer command to arrive. A newly entered command after the freeze is retained
for the next tick. When a tick is due, both consoles execute P1's command, then
P2's command, then the identical physics update. If the peer frame is missing,
physics waits rather than allowing the simulations to diverge.

Team identity costs no per-lemming state: slots 0..29 are P1 and 30..59 are P2.
P1's live skill inventory reuses `LevelMeta.skills[]`; only P2 requires a second
14-byte inventory.

The transport uses UART0. A physical direct link needs crossed TX/RX and common
ground according to the serial/link connector wiring of the target Uzebox hardware.

## Invertislands stress/link map

`MEGALEMM.DAT` is pack version 7 and contains 26 directory entries:

- entries 0..24: the existing 25 curated single-player levels
- entry 25: hidden link-only `Invertislands` by Hyperlodge

The normal selector still reports and cycles only 25 levels. Invertislands is
loaded only by LINK P1/P2.

The link map keeps the Lix source's half-scale geometry, two hatches, two exits,
30 lix per player (60 total), and unlimited Blocker/Builder/Miner inventory. Its
release interval is intentionally adapted to four 15 Hz physics ticks so that
30+30 link play is also a real 60-lemming hardware stress test.

The original Lix 60-second multiplayer timer is not implemented yet. This first
link version ends after the 60 lix are accounted for; score is credited to the
owner of the exit used.

## Data layout

Pass 23 changes the packed level directory from UZLP v6 to v7 while retaining
the 144-byte entry size. The generated data file is laid out as:

    UZLP v7 directory
    25 original solo level streams
    Invertislands streams
    UZMU music directory + 19 music streams

The music pack offset is regenerated after adding the link map; this is required
because the audio producer expects UZMU immediately after the final level stream.

## Building

The normal build still uses `default/MEGALEMM.DAT` as the external dependency.
`avr-gcc` is not available in the development container used for this pass, so
the final ATmega644 flash/SRAM figures must be checked with the normal Uzebox
AVR toolchain before release.
