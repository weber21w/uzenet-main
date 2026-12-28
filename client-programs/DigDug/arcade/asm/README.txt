Assembly-only runtime
=====================

The active128K target compiles39 assembly inputs and no C translation units.
Build with make -C arcade/game-128k -j4. The makefile disables implicit build
rules and audits every compile input. avr-gcc is an assembler/link driver here;
its -x option is assembler or assembler-with-cpp, never C.

runtime/ contains17 maintained compiler-emitted assembly baselines exported
from the verified iteration123 configuration. Their initial assembly-only UZE
was bit-identical to123 before hand changes. Compiler/debug type records have
been removed for readability. These files are assembly sources now, not files
regenerated from C during the build. Most gameplay is still compiler-derived
assembly; conversion alone was not an optimization or a hand-written port.

optimized/ contains deliberate hand replacements. provenance.json records
the original module/source hashes and replacement ownership. The initial
batch replaces DrawEnemiesRotating, ArcadeEnemyFireLength, and six packed
rock getters. Iteration125 adds Read (combined native-border validation and
terrain lookup) and ArcadeEnemiesFrame (byte-sized alternating bank loop).
These two replacements are included in enemy_core.o to preserve relative
call locality; the dependency inventory follows assembler .include files.
Iteration126 also hand-replaces ArcadeEnemyWalkable: incremental probe
addresses, the downward escape restriction and a final passage tail call.
Iteration127 hand-replaces Pursue, removing 16-bit boolean/index/direction
bookkeeping while retaining candidate writes before reverse rejection.
Iteration128 manually optimizes ArcadeEnemyUpdate's compiler-derived control
flow: three saved registers instead of five, a byte slot/hook comparison,
and carry-safe byte animation indexing. It is labelled as a manual edit of
the compiler baseline rather than a from-scratch rewrite.
Iteration129 dispatches ArcadeEnemyStep's deflation path before saving its
twelve registers. The compiler-derived movement body remains identical to
128; continuing movement pays one extra pointer-copy cycle.
Iteration130 keeps Walk's byte slot in r13 and reuses r16:r17 for the fire
address. This removes r8:r9 and the duplicate slot setup from the movement
frame, leaving ten saved registers. The step-entry test now checks that
current frame contract; its earlier body-identity check remains frozen in
the iteration129 evidence. This is still compiler-derived control flow with
manual register allocation, not a from-scratch movement rewrite.
Other existing hand-written blitters, player/contact/audio
helpers live in kernel_local/. kernel/ is the active private assembly video
integration; tools/build_local_kernel.py is not invoked by this target.

short-branches.json records283 software CALL/JMP -> RCALL/RJMP conversions
made using linked address ranges. Fixed-cycle kernel, mixer, core/video
baselines were excluded. Never use global linker --relax on this target:
timed ISR/raster assembly has explicit cycle budgets.

C sources remain only for independent test oracles, provenance and other
targets. Editing arcade/*.c does not change the active assembly target.
Edit the maintained assembly instead. Do not re-export it over hand changes:
migrate_runtime_assembly.py refuses to overwrite existing provenance.

Data/layout contracts in provenance.json pin the generated tables and header
layouts captured in the baseline. A change to those inputs fails the audit;
synchronize the corresponding assembly constants/tables and run comparisons
before updating the contract. Do not remove the check to accept stale tables.

audit.json and OPTIMIZATION_QUEUE.txt inventory170 ELF-annotated linked
routines, classify their origin, and rank static code/register/division costs.
The ranking is triage, not a dynamic execution profile. Untyped kernel and
toolchain labels are outside this count. The largest remaining manual targets
are ArcadeEnemyStep, Track, ArcadeInputFrame, ArcadeRockStep, and
DrawSceneBackground. Removing C compilation does not make these fully tuned.

Useful checks:
  python3 tools/audit_assembly_runtime.py
  python3 tools/shorten_runtime_branches.py --check-only
  python3 tools/test_assembly_helpers.py
  python3 tools/test_enemy_navigation_asm.py
  python3 arcade/tools/test_enemy_read_cuzebox.py
  python3 tools/test_enemy_walkable_asm.py
  python3 arcade/tools/test_enemy_walkable_cuzebox.py
  python3 tools/test_enemy_pursue_asm.py
  python3 arcade/tools/test_enemy_pursue_cuzebox.py
  python3 tools/test_enemy_update_asm.py
  python3 arcade/tools/test_enemy_update_cuzebox.py
  python3 tools/test_enemy_step_entry_asm.py
  python3 arcade/tools/test_enemy_step_entry_cuzebox.py
  python3 tools/test_enemy_fire_registers_asm.py
  python3 arcade/tools/test_rock_access_cuzebox.py
  python3 arcade/tools/test_enemy_rotation_cuzebox.py

The default build distributes only the padded UZE with its packrom dependency.
The matching ELF is optional debugger material, not a runtime dependency.
