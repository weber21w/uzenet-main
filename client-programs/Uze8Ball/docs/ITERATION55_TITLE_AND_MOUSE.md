# Title menu and shared joypad/mouse input

The SPI cartridge opens on a title screen with LOCAL MATCH, ONLINE MATCH,
PRACTICE, RACE 1/3/5 and CONTROLS. The local-only profile omits ONLINE MATCH.
Up/Down chooses an item; Y/Start confirms. Left/Right changes the race or cycles
play modes. Move a mouse vertically to choose and left-click to confirm.
The title retains the selected mode and race when returning from play.

## Ports and devices

A single-player session (practice, CPU where enabled, or one console's online
seat) merges both physical ports. A joypad on one port and a mouse on the other
can operate together. Local two-player gameplay reads the active player's
port: port 1 belongs to P1 and port 2 to P2. The title and controls screen accept
either port. No input-device selection or restart is required.

The foreground reader uses the UzeVBP/Hyperkin polling cadence already used by
Shadowgate in this tree. Kernel VSync controller reading and its stock mouse
reader are disabled for SPI builds. Both data lines are clocked together;
mouse extension bits are read only when a mouse signature is present. Signed
magnitude motion is decoded, accumulated between consumed game inputs and
saturated to ±127 counts per axis. Mouse sensitivity bits cannot become L/R
button presses. SuperMouse NES button bits remain usable alongside motion.
The reader reuses the kernel's existing controller words and connection byte;
it adds no static input buffer. Physical Hyperkin and SuperMouse hardware still
need testing; the completed checks use the emulator's serial device model.

## Mouse controls

| Context | Motion | Left button | Right button | Both buttons |
| --- | --- | --- | --- | --- |
| Title | Vertical selection | Select / cycle race | Controls | Select |
| Ball placement | Move cue ball | Place | — | Pause |
| Aiming | X: 0.25° per count; Y: power | Shoot | Spin | Pause |
| Spin | X: side; Y: top/back | Shoot | Elevation | Pause |
| Elevation | Y: elevation | Shoot | Aim | Pause |
| Called pocket | — | Confirm | Next pocket | Pause |
| Paused | — | Resume | Title | Retry saved practice shot |
| Break choice | — | Accept | Rerack | Rerack |
| Rack/match result | — | Next rack / rematch | Title | Next rack / rematch |
| Practice editor | Move selected ball | Place | Open options | Aim |
| Practice options | Vertical selection | Next ball / hide / clear / aim | Back | — |
| Practice review | — | Retry | Edit | Play on |
| Controls / matchmaking | — | Back from controls | Back / cancel | Back from controls |

Joypad controls remain available throughout. A in the practice editor also
opens its options. Chords should be pressed together; a left click immediately
acts in the current context. Held raw mouse buttons retain their history when
screens change, preventing placement confirmation from also shooting.

## Online input and rendering

Online exchanges negotiate deferred ordinary Room profile 6 with four bytes per
sample: joypad and mouse button flags plus two signed relative axes. The same
confirmed sample drives both peers; mouse movement never changes local game
state while waiting for its grant. Retries retain their original sample.
Physics block lookahead retains button flags only because aiming/placement
motion has no effect while balls roll. Both peers hash the resulting shot setup.
Current endpoints and the server must support ordinary Room widths 3/4; the
older two-byte redundant profile cannot carry simultaneous full input.

To fit input code below the 60 KiB bootloader limit, SPI balls share identical
silhouettes and tint only their existing colour index during composition.
All 89 logical full-size ball codes expand to their original pixels. Both SPI
framebuffers still pass an independent oracle using the original uncompressed
art, including dirty restoration, overlays and interrupted-transfer retry.
The bitmap's completed-frame swap and table/pocket masks are unchanged.

## Validation

Host gameplay, geometry, audio, art and new mouse context tests pass. Network
fixtures cover four-byte grants, confirmed positive/negative axes, inactive
seat input, immutable retries, corrupt/partial replies, overlapping checks and
pause. Native serial-packet tests cover either-port practice, SuperMouse pad
bits with motion, separate joypad and mouse input in the same field, mouse-only editor options, both local player turns, sensitivity
filtering and held clicks. Joypad title tests cover every option and return path.
A complete local race-to-one finished legally, 1–0 in sixteen shots, and rematch
reset scores. Tests inject controller packets and observe SRAM without writing
game state; static-data and main-stack margin watches remained clear.

The full-power break completed 237 physics steps, with 10.70 seconds between
its first and last completed steps versus 10.724 seconds of simulated time.
Maximum recorded phase lag was one video field. All 653 consecutive captured
break fields passed the pocket-core and isolated mass-ball-dropout scan.
Physical hardware validation remains outstanding.

The cartridge contains 61,176 program bytes, 3,258 bytes of static SRAM and a
400-byte main-stack reservation. Its static-data gap before the palette is
70 bytes. Distribution is one 61,992-byte padded `.uze`, including its 40-byte
embedded dependency manifest; 128 KiB SPI RAM is required. Copy only that `.uze`
to the SD card.

See the receipts in `docs/validation/iteration55_*` and the title/menu captures
in `docs/previews/iteration55_*`. Live-service publication results are recorded
separately from emulator-only device checks.

## Live Uzenet release check

Two current-firmware AVR emulations completed a legal race-to-one on uzenet.us,
1–0 after twelve controller-driven shots, ending on the called eight. Every
shot passed the real-time pacing limits and both peers agreed on the result.
The full-power break completed 237 physics steps in 10.717 seconds between the
first and last completed steps, versus 10.724 seconds of simulation. Maximum
phase lag during that break was three video fields. The harness continued the
same two emulator sessions and continuous recordings from an aiming screen
using the existing B fast-aim modifier; no game state or score was injected.
The first attempt used an older emulator executable that rejected wide input;
the completed test used an isolated build from the current firmware sources
with mutual TLS and server CA verification enabled. CUEX 3/4 identities were
reused without rotation.

The two finalized recordings contain 18,947 and 18,948 reviewed fields. Neither
contains an isolated mass ball dropout. Pocket-core flags covered entering and
shrinking balls, cue artwork, and the called-pocket eight-ball marker. All 48
distinct flagged images from each recording were inspected in contact sheets;
no independent pocket background changes remained unexplained. Three conservative
background-colour flags in player 1's video occurred at a shrinking green ball's
edge; full field 16492 was inspected as well. The public video receipt retains
these flags and review evidence rather than dropping them.

Build 6 is published at https://uzenet.us/downloads/uze8ball-build6/UZE8BALL.UZE
and the Uze8Ball catalog entry. The published cartridge SHA-256 is
`4830782f650be8837711522de3e98d27a7cdca5f08163b0648b753b37c382279`.
The publication preserves previous releases and other download cards.
