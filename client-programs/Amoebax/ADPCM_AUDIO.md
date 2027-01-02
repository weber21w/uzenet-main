Amoebax now defaults to MegaBomber's hybrid scanline mixer: 4-bit fast16
ADPCM music and 2-bit precedent ADPCM effects at 15,720 samples/s. The
assembly scheduler and lookup tables were copied from MegaBomber. Its
VSync hook, pre/post-equalization sync pulse edges, and UART ring index masks
were adapted to the shared Amoebax kernel. Unlike MegaBomber's private kernel,
the shared kernel requires the mixer to emit the 68-cycle vertical-sync pulses.
The scheduler table uses fixed-width NOP/RJMP entries so linker relaxation
cannot shrink its four-byte stride. Each entry retains the original three-cycle
dispatch cost. The UZE header requests 32 SPI RAM banks (2 MiB) for emulators.

Every one of the 262 lines in a field plays a sample, vertical sync included, so
audio must be encoded at 15,720 Hz. If the original FLACs are not at hand,
`tools/rerate_music.py` converts a bundle encoded at another rate.

Build in `default` with `make all`. `make ADPCM=0 all` selects the original
inline effects backend; `make SOUND=0 all` disables audio. Backend changes
automatically invalidate compiled objects. Python 3 and ffmpeg are required
to regenerate audio. The RAW sources are unsigned mono 8-bit at 16 kHz;
`tools/build_adpcm_audio.py --raw-rate RATE` permits another source rate.

`default/Amoebax.uze` contains backgrounds and the complete title, brave,
final, classic, round, and warning FLAC arrangements plus clear, select, score1, small-stone, stick, move, and
stone-large effects. Copy it to the SD card as `AMOEBAX.UZE`. Audio occupies
less than 2 MiB of SPI RAM, so the board/emulator needs 2 MiB SPI RAM.
Startup preloads resident effects and Round/Warning music, then Title. Missing SD audio or insufficient
SPI RAM leaves audio silent; the game can continue.
Music loading displays a single `LOADING XX%` line with seven rendered scanlines,
restoring the full display after loading (including read failures). It reads sector-aligned 512-byte chunks
using the compositor's unused startup scratch, adding no persistent SRAM.

Title loops on the title screen. Rounds cycle Brave, Final, Classic, then Brave
again; returning to the title restarts Title. Each track loops within its own
independently encoded segments of at most 30 seconds. Each round loads only its
selected track into a reusable music area; returning to the title loads Title.
Round music replaces gameplay music when either player wins/loses and stops
after one playthrough. Warning
temporarily replaces the current round track when settled cells reach the top
three visible rows of spawn column 3, or a well holds at least 54 of its 72
visible cells. Danger is reevaluated only when a new pair spawns after gravity,
chains, and incoming garbage have resolved. Each well holds its previous danger
state throughout resolution, so garbage falling through the top cannot switch
music. Recovery requires column 3's top four visible rows to be clear and at
most 48 occupied visible cells. These entry/recovery thresholds are this port's
music policy, informed by the upstream loss check on settled spawn column 3:
https://sources.debian.org/src/amoebax/0.2.1%2Bdfsg-6/src/Grid.cxx/
When both wells recover, the saved decoder/FIFO/address state resumes the previous music at
its paused position. Round and Warning stay resident, so these changes need
no loading screen. The font generator preserves glyph strokes within rows
0..6 and leaves row 7 black, verified by the asset tests.
Background SD transfers temporarily suspend and then restore both mixer
streams at a completed SPI transaction boundary. Effects retain priority
(score > garbage impact > stick/movement). Scoring variants contain only
score1.raw; clear.raw is not blended into the score resources.
Precomputed score variants retain the original two-semitone
rise per chain (depths 1 through 32) without increasing scanline decoder work.
Music uses gain 255 (formerly 200). The output routine adds scaled channels
with a 16-bit intermediate and saturates to 0..255. The linked-routine test
executes all 65,536 sample combinations at 255/224 and 255/255 gain to verify
that overflow clamps instead of wrapping. The seven-background build uses
opaque framed title, pause, countdown, and result panels; pause panels belong
to the player who pressed Start. Losing wells explode in rapid row bursts.

Run `sh tests/run_adpcm_tests.sh` from the project root for the asset ABI,
SPI seek timing, and sound dispatch tests. Listening and gameplay timing on
the target board are still needed to confirm playback quality and frame load.


