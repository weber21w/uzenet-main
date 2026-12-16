# HUD, precise aiming, shot sounds, practice and match flow

The working SPI cartridge includes all five gameplay-polish changes. It keeps
the clearer ball groups and walnut table from iterations 52/53.

## HUD and aiming

The header uses native eight-pixel columns so neighbouring labels no longer
overwrite each other. It shows the active player, assigned group, remaining
group balls, match score and race target. Aiming shows power as a percentage
and the shot angle to quarter-degree precision. Spin and elevation keep their
contextual controls visible; a previous foul does not hide the aiming readout.
Called-pocket and risky-shot warnings remain available.

Normal Left/Right taps still move one degree, with the existing delayed repeat.
Hold A with Left/Right for 0.25-degree steps. Hold B for fast one-degree-per-tick
turns. A fine adjustment changes the actual Q16.16 shot impulse and the aim-guide
direction through interpolation of the adjacent Q15 direction entries. The cue
art retains its existing coarse pose bins. The fractional angle is included in
the online peer checksum and resets for a new shot setup or rack.

## Shot feedback

Cue contact has a short descending click, cushion impacts use a lower, softer
tone, and pocket drops have a low resonant tail. Soft, ordinary and hard ball
contacts select separate timbres from impact strength. Existing volume scaling,
strongest-impact coalescing and special-event priorities remain in place.
All patches use the existing three embedded waveforms and supported mixer
commands. No additional audio buffer or runtime asset file is needed.

## Practice

Select PRACTICE from the online cartridge's title mode selector. In a local-only
build, X on the title is the direct practice shortcut. These controls assume a
SNES-compatible joypad:

| State | Controls |
| --- | --- |
| Editor | L/R selects a ball; D-pad moves its coloured preview; Y places it |
| Editor | B hides the selected object ball; Select clears all object balls |
| Editor | X returns to aiming after the cue ball is on the table |
| Aiming | X opens the editor; L restores the last shot's starting state |
| After a shot | Y restores the shot; X edits the resulting layout; A plays on |
| Paused practice | Y restores the last shot; Start resumes; Select returns to title |

Placement rejects overlaps and stays within the playing surface. A hidden ball
can be selected and placed again. The editor identifies balls by their billiard
number and displays whether the selected ball is in or out.

Immediately before a practice stroke, the cartridge saves all sixteen complete
ball records, match setup and fractional angle at SPI address `0x8000`. This is
above the two framebuffer/cache regions. Transfers use interrupt-safe 32-byte
chunks. Retrying restores positions, ball identities, pocketed state, orientation,
velocities, spin, power, elevation and aim. Practice returns to a review state
after motion stops and does not award racks or apply competitive turn changes.
The snapshot is temporary SPI storage and lasts for the current powered session.

## Match screens

Rack and match wins show a quiet central result panel, the winner, score and race
target. Between racks, the header names the next breaker. Y advances to the next
rack or starts a rematch with the same race setting; B returns to the title.
Start remains available for the existing continuation flow. Scores reset for a
rematch and alternating breakers remain intact. The active online seat confirms
the continuation through agreed controller input.

## Validation and cartridge

`sh tools/run_host_tests.sh` now includes the SPI feature suite. It checks
quarter-degree wrap and real shot direction, overlap rejection, exact snapshot
restoration, practice scoring isolation, retry from pause, the result panel,
one-button rematch and contextual HUD hints. Audio tests check every patch's
commands, termination and waveform indices, plus strength-based timbre selection.
The existing gameplay, collision, ball-art and audio suites pass.

`sh tools/run_uzenet_tests.sh` includes confirmed quarter-degree input and state
checks. `sh tools/run_bitmap_tests.sh` still compares both complete framebuffer
banks against an independent pixel oracle, including all sixteen balls and dirty
background restoration.

Controller-only AVR validation exercises the editor, quarter-degree aiming,
actual shot playback, byte-exact retry and paused retry. It also plays a complete
local race-to-one and checks the result panel and quick rematch. Read-only SRAM
observations and actual joypad inputs are used throughout. The local controller
planner evaluates the actual selected power because its sampling can settle two
power/placement units either side of a requested value. Game state and scores
are never injected. Stack watches cover the 64-byte static-data gap and the
lowest sixteen bytes of the main-stack region.

The final cartridge completed a legal local race-to-one, 1–0 after sixteen
shots, ending on the called eight. The same controller session confirmed that
one press starts a rematch with zeroed scores and the same race setting. Both
stack watches remained clear. A separate run correctly awarded the opponent
an early-eight loss. All 448 fields of the native practice recording passed
the pocket-stability scan with no pocket-core changes or isolated mass ball
dropouts. The complete-frame host oracle supplies broader ball-render coverage.
The actual audio recording is non-silent and remains below full-scale amplitude.

See [host/build checks](validation/iteration54_units.json),
[AVR practice/match/rematch](validation/iteration54_emulator.json),
[early-eight rule](validation/iteration54_early_eight.json),
[native video scan](validation/iteration54_video.json), and
[audio/media receipt](validation/iteration54_media.json).
The [screen captures](previews/iteration54_features.png) and
[native practice recording](previews/iteration54_practice.mp4) show actual AVR
output; the recording includes its mixer audio.

Physical hardware testing and a fresh two-copy full match on uzenet.us
remain outstanding for this revision. The public catalog still serves build 5.

The online cartridge uses 61,146 program bytes and 3,264 static SRAM bytes.
Static data ends at `0x0dc0`; the 64-byte gap before the reserved palette and the
400-byte main-stack region are preserved. Program bytes remain below the 60 KiB
bootloader limit. No practice ball-state copy is allocated in AVR SRAM.

Distribution is one 61,992-byte padded `.uze`, with its 40-byte dependency
manifest concatenated through `packrom dependency=`. All graphics and sound
assets remain embedded. Copy only the `.uze` to the SD card; it requires 128 KiB
SPI RAM. Both online players must use the same complete cartridge and race.

Tested SHA-256:
`d356a7e330e1fc53c4709fcaef0d2b6f75225141d80e3d39dd126e0949a78748`.
