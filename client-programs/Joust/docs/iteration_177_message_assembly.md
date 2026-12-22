# Iteration 177: message and popup timer assembly

Local v1 development build 48, not published. Official public build remains 46.
Remove the title's A START / P2 JOIN footer; the three choices and centered
skill selector remain. No prompts are added in its place.

Standalone tools/native_messages_avr.S replaces ClearHudDisplayStringBuffer,
DisplayGameMessage, ManageMessageTimers and native ProcessScorePopups. Its
private display helper also replaces the C message copy/timer/wave-digit path.
The original C and its tables remain for desktop and independent reference use.
The builder generates compact RAM offsets and assembly table data, verifies
all fixed spans, and includes this source in ROM provenance.

Pending lines are admitted in descending order 3 to 0. Each admission reads
the current target-line timer, so earlier messages can change later admission.
Invalid pending messages are consumed exactly as in C. Timers 128..255 remain
inactive; zero wraps to 255, and only a decrement to zero clears 16 bytes.
The wave label patches the same digits after copying the original text.
MUL restores AVR's zero register; game CPU carry is preserved. No permanent
scratch RAM or shared kernel/firmware changes are introduced.

The combined prompt removal and assembly change saves 246 application flash
bytes compared with build 47: 56,966 used, 4,474 free. Fixed SRAM is unchanged
at 2,286 bytes, including the original 1,213-byte game state; 49 RAM tiles and
242 stack bytes remain. Video is 60 Hz; gameplay/composition remains 30 Hz.

All 34,560 independent AVR comparisons pass, including full game RAM,
outer boundary canaries, zero register and game carry. There are 24,576 cases
covering 24 pending values (all messages and invalid/sentinel values), every
timer byte and all four lines; 4,096 simultaneous-line cases; all 256 values
in each of 12 popup slots; 512 scheduling cases; 256 HUD clears; and 1,024 each
of idle and expiry combinations. The idle assembly message pass takes 72
cycles in the isolated -Os fixture. Benchmarks are not whole-game speedups.

Menu host tests and actual ROM checks cover four skill labels, the removed
footer and all 16 pad/button high-score dismissals. Screens were visually
inspected. All 13 video scenes have zero source-pixel mismatches, bad sync
frames or compositor overruns. Paired actual ROMs complete 105 matching
multiplayer states with late join, both-seat re-entry/quit, solo wave-1 restart,
48 untouched stack guard bytes, no UART errors, and sample/synth backends.
A fresh public-browser emulator profile loads the complete unchanged appended
sample pack successfully without a sidecar or configuration overrides.
All 47 kernel source hashes match. Hardware/listening testing is not claimed.

Exact report: default/native/iteration177-verification.json. Matching ROM,
ELF, HEX, budget and source digest: default/native/iteration177-build48/.
Tests: tools/check_messages_assembly.py, tools/check_joust_menu.py,
tools/check_joust_menu_runtime.py, tools/check_native_video.py,
tools/check_joust_room.py and tools/check_web_sample_audio.cjs.
