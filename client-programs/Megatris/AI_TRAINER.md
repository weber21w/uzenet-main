# Megatris AI population trainer

This is an emulator/hardware training build. The normal Megatris release keeps its 60 Hz AI deadline, input cadence, gravity, and CPU-vs-CPU attract behavior unchanged.

## Build

```sh
cd default
make trainer
```

The trainer produces `MegatrisTrainer.hex` / `.eep` / `.lss` and deliberately does **not** run `packrom`; it does not need to fit the 60 KiB `.uze` payload limit.

The trainer is silent but keeps the stock four-channel inline HSYNC mixer so Mode 1 scanline timing is unchanged. `uzeboxSoundEngine.c` is omitted, game-side song/SFX calls compile to no-ops, and a trainer-only empty `ProcessMusic()` supplies the inline mixer's ABI hook.

Default training parameters are:

```text
population                    8 genomes
trial cap                     320 settled pieces
routine scenarios             2 (clean + rotating burst/ramp)
routine seeds                 1 per scenario
best qualification scenarios  3 (clean/burst/ramp)
best qualification seeds      2 per scenario
absolute survival floor       90%
best-ever recheck interval    8 generations
```

They can be overridden, for example:

```sh
make trainer TRAIN_TRIAL_PIECES=500 TRAIN_EVAL_SEEDS=2 \
  TRAIN_DIRECT_SEEDS=3 TRAIN_BEST_CHECK_INTERVAL=6
```

The EEPROM layout fixes `TRAIN_POP_SIZE=8`. Keeping the population in EEPROM instead of SRAM is intentional: eight 78-gene `int16` genomes would otherwise consume about 1 KiB of the ATmega644's 4 KiB SRAM.

## Single-CPU evaluation

Only field 0 is serviced. Field 1 is an inert sink used only so the normal VS attack/cancellation rules can stay enabled; outgoing attack is recorded but never delivered to field 1.

For `AI_TRAINER=1` only:

- `cpuFrameExpired()` never aborts a search at VSync;
- `processCpuControls()` feeds the incremental planner full 255-work chunks until the complete two-ply decision is ready;
- CPU action cooldown is zero;
- trainer gravity is set to 120 simulation ticks;
- the trial loop does not wait for VSync between state-machine steps.

The normal game does **not** use any of those exceptions. Its AI remains frame-budgeted and human-paced.

## Faster routine evolution

Routine generations now spend computation only where it contributes directly to selection.

Every generation contains **clean stacking** plus one pressure workload. Odd generations use **burst** pressure; even generations use **ramp** pressure. The old steady-garbage scenario was removed because the early/middle ramp phases already exercise regular low-intensity garbage.

The population is evaluated once on that generation's two workloads. After crossover/mutation, only the new child is evaluated on the same exact seeds and workloads. Its result is compared against the already-cached fitness of the weakest population member. The weakest genome is no longer simulated a second time merely to qualify the child.

Accepted children are also no longer challenged against best-ever immediately. Best-ever qualification happens only for the current population leader every 8 generations (and generation 1). That qualification remains deliberately thorough: candidate and incumbent each run clean, burst, and ramp under two independent seeds.

At the default 320-piece cap, routine work falls from roughly 15,360 piece placements per ordinary generation to about 5,760:

```text
population: 8 genomes x 2 scenarios x 320 = 5,120
child:      1 genome  x 2 scenarios x 320 =   640
routine total                                  5,760
```

A periodic best-ever check adds 3,840 placements once every 8 generations, averaging another 480 per generation. This is roughly a 3x improvement over the previous trainer when the old child/best qualification overhead is included.

## Synthetic garbage scenarios

Every genome in a comparison receives the same piece seed and deterministic pressure function. Garbage is queued immediately after a settled board is scored, so the following piece gets one normal opportunity to cancel the pending attack before `processGarbage()` raises the stack.

The active scenarios are:

1. **Clean**: no incoming garbage; measures basic stacking and long-run stability.
2. **Burst**: deterministic irregular 2-3 line attacks, averaging roughly one burst per nine pieces.
3. **Ramp**: starts gently, then progresses from roughly one line every 12 pieces to 2-3 lines every five pieces late in the trial.

The pending garbage queue is capped at 12 lines so a poor genome is pressured heavily without spending unbounded simulation time draining an enormous queue.

## Evolution loop

This is a steady-state genetic algorithm. Tournament selection chooses two parents, uniform crossover with occasional midpoint blending creates a child, and one or two genes mutate. BUILD, BALANCED, and SURVIVE structural groups are L1-normalized to remove meaningless global scaling.

The 90% survival floor remains in place. It is only a comparison rule and requires no extra simulation, so it provides useful protection against a child that scores well on secondary metrics while collapsing much earlier.

## Fitness

Fitness is external to the genome's own weighted heuristic. Comparison is lexicographic:

1. fewer scenario top-outs;
2. more settled pieces survived;
3. more synthetic pressure lines reached while surviving;
4. more lines cleared;
5. lower average fixed board-quality cost;
6. more outgoing attack plus incoming garbage cancelled.

The fixed board-quality cost includes holes, bumpiness, non-well height range, quadratic cliffs, isolated towers, max/aggregate height, an extra quadratic max-height penalty above 8, and an independent S/Z clean-fit receptiveness cost. A legitimate clean edge Tetris well is excluded from range/cliff/tower penalties.

The live move evaluator still uses the full 78-gene two-ply AI with HOLD branching, reachability validation, BUILD/BALANCED/SURVIVE strategy, immediate reachable-Tetris priority, NEXT/HOLD receptiveness, landing-height terms, and garbage/B2B tactics.

## EEPROM persistence

Trainer schema version 5 is unchanged, so existing trainer EEPROMs continue directly from their current generation/population after upgrading to this faster trainer.

The 8-member population occupies CRC-protected fixed slots at `0x0000..0x057f`. Trainer generation/RNG/replacement state is stored at `0x0580`. Best-ever is independently double-buffered at `0x0600` and `0x0700` with CRC16 and commit-last magic.

Export emulator EEPROM and inspect it with:

```sh
python3 ../tools/decode_ai_trainer_eeprom.py eeprom.bin
python3 ../tools/decode_ai_trainer_eeprom.py eeprom.bin --population
python3 ../tools/decode_ai_trainer_eeprom.py eeprom.bin --json
```
