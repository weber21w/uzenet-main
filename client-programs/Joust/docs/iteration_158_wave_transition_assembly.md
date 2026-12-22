# Iteration 158: wave transitions and initialization in assembly

Local v1 development build 30 adds tools/native_wave_transition_avr.S, replacing
SetAnyPterrysToLeaving, AwardEndOfWaveBonuses, DisplayLevelStartMsg,
SetupNextLevel and InitializeWave. The C bodies remain as an independent oracle
and are excluded from the native runtime. Public table/arithmetic helpers,
wave/platform configuration, egg-wave setup and ES scheduler remain C.

Pterry retirement visits 12 down to 10, skips dead/defeated objects, changes
other states to leaving and sets countdown high to twelve. Bonus dispatch
preserves gladiator/team/survival priority. Gladiator flags clear after the
first message callback. Team score additions share the same scratch without
reloading it before player two; team and survival result flags are reread
after score callbacks. Final points messages and scheduler writes retain order.

Level transition gates on GameActiveFlag before callbacks, retires pterrys,
awards bonuses, then reads level and BCD anew. Byte wrapping, signed high-bit
level behavior, the 0x28-to-0x20 clamp, zero BCD and malformed BCD behavior are
preserved. Only levels one/two schedule intros; an existing transition index
is retained. The level-start sequence keeps AI setup, wave configuration,
score, lives, pterry retirement and message calls in the original order.

Initialization clears both egg-point levels before respawn calculation, copies
the resulting countdown high into the original scratch arrays, initializes
aggression and returns early for egg waves. Other waves spawn descending bird
slots from a saved wave index; type bytes are read anew before each spawn.
Pterry-wave and level checks happen after spawn callbacks. Only this loop saves
a register; the new routines introduce no permanent SRAM.

## Differential verification

    python3 tools/check_wave_transition_assembly.py

Five suites pass 8,192 cases each (40,960 total), comparing every one of the
1,213 packed RAM bytes, CPU carry and callback trace. Display, score, AI setup,
respawn and bird spawn are recording boundaries, including register/pointer
clobbering and changes to flags, scratch, level, BCD, enemy types and maximum
index. Existing C wave/platform setup is shared by both level-start paths;
it is not claimed to have been ported or independently verified in this pass.
Production respawn and scoring assembly were verified in earlier iterations.

Inputs cover all level/BCD byte values across the suite, all pterry state
bytes, mixed wave flags and priorities, zero/nonzero result flags, game-active
suppression, scheduler preservation, valid spawn counts one through eight,
egg-wave early return, level-15 aggression and post-callback decisions.

| Fixture | Assembly cycles | C cycles | Reduction |
| --- | ---: | ---: | ---: |
| leaving | 466,560 | 5,477,248 | 91.5% |
| bonuses | 101,842,144 | 101,831,914 | 0.01% slower |
| start | 311,747,403 | 316,758,091 | 1.6% |
| next | 51,573,274 | 54,363,531 | 5.1% |
| initialize | 215,464,048 | 222,117,360 | 3.0% |

Timings include expensive callback recording and, for level start, shared C
wave configuration. Bonuses are effectively unchanged, slightly slower by
10,230 cycles over 8,192 fixture calls. Other fixture paths use fewer cycles.
These are isolated -Os comparisons, not production-LTO or whole-game speedups.

## Build budget

Program size is 53,852 bytes, 170 fewer than build 29, with 7,588 application
flash bytes free. Fixed SRAM stays 2,284 bytes: 49 RAM tiles and 244 bytes for
stack (240 required). No additional tile is claimed. JOUST78.UZE remains a
single 191,702-byte file with the unchanged 129,750-byte embedded sound pack.

## Runtime verification

All 13 rendering scenes pass with zero pixel mismatches, sync/cadence errors,
or compositor overruns. Minimum rendering stack guard is 49 bytes.

Audio passes with both voices and supplemental effects, SD-to-SPI loading and
silent gameplay without BL5. The watched stack guard is 48 bytes, and maximum
line deviation is two cycles. Final results are recorded in
default/native/iteration158-verification.json.
Paired multiplayer passes 105 matching states, late join with host progress
retained (64 transfer fields), solo wave-one restart, both-seat re-entry
and quit. Both peers have sample audio enabled; UART errors are zero and video
stays 60 Hz. ROM hash matches the verified local artifact.

Shared firmware is unchanged. Build 30 is unpublished and not hardware tested.
Next: wave/platform configuration, egg-wave setup and ES scheduler.

ROM SHA-256: 6969add6cb7730761585448ed1611dc032c8039d51213018f5b961bb6bf8d306
