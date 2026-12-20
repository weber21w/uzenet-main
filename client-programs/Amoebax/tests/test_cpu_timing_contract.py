from pathlib import Path

mk=Path('default/Makefile').read_text()
main=Path('main.c').read_text()
ai=Path('amoebax_ai.c').read_text()
timing=Path('amoebax_timing.c').read_text()

assert 'SCREEN_TILE_ROWS ?= 26' in mk
assert 'CPU_TIMING_DIAG ?= 0' in mk
assert 'timing:' in mk and 'CPU_TIMING_DIAG=1 all' in mk
assert 'CPU_TIMING_GUARD_LINES ?= 0' in mk
assert '-DAX_CPU_TIMING_DIAG=$(CPU_TIMING_DIAG)' in mk
assert 'amoebax_timing.o' in mk
assert 'SetRenderingParameters' in main
assert 'AX_TimingBeginFrame(GetVsyncCounter())' in main
assert 'ax_timing_vsync_synced' in main
assert 'AX_TimingDisarm()' in main
assert 'ax_timing_armed' in timing
assert 'AX_TIMING_PHASE_AI_RESOLVE_SCAN' in ai
assert 'AX_TIMING_PHASE_AI_RESOLVE_COMP' in ai
assert 'GetVsyncCounter()' in timing

assert 'AX_TimingLastAIPhase' in timing
assert 'phase >= AX_TIMING_PHASE_AI_BEGIN' in timing
assert 'u8 queue[4]' in ai
assert 'AX_AI_OverlayFlood(b,x0,y0' in ai

print('amoebax CPU timing diagnostic contract: OK')

# Pass 2aq/2ar peak-time contract: exact flood must be queue-driven, the final
# shape scan must stay eliminated, and clear-producing candidates must be
# deferred so a heavy cascade runs alone on its next video frame.
game=Path('amoebax_game.c').read_text()
assert 'ax_work_pending_rows[AX_BOARD_H]' in game
assert 'AX_SMALL_CLEAR(ax_work_pending_rows, AX_BOARD_H)' in game
assert 'AX_AI_FinalSimShape' not in ai
assert 'ax_ai_plan_heavy_pending' in ai
assert 'exact cascade is deliberately deferred to a clean frame' in ai
assert 'Never start another candidate in a frame that completed an exact' in ai

# Pass 2ar peak scheduling: a planner completion or imminent half-step must
# not be combined with CPU steering in the same frame.
assert 'AX_TIMING_PHASE_AI_PLAN_DONE' in ai
assert 'b->pair.drop_timer<=1u' in ai
assert 'clean drop-only frame before' in ai

# Manual sprite background restore is now demand-driven; the initial direct
# RestoreBackground call establishes the 15-user-tile boundary.
render=Path('amoebax_render.c').read_text()
assert 'static u8 ax_compositor_dirty' in render
assert 'if (ax_compositor_dirty)' in render
assert 'ax_compositor_dirty = 1u' in render

# Pass 2aw P1-priority scheduling: quiet frames retain the normal two-candidate
# budget, while player visual/resolver work can reduce or suppress search.
assert 'u8 ai_plan_budget = AX_AI_PLAN_PER_FRAME;' in game
assert 'ai_plan_budget = 0u;' in game
assert 'p1_phase_before == AX_PHASE_GRAVITY_START' in game
assert 'p1_phase_before == AX_PHASE_CLEAR' in game
assert 'plan_budget==0u' in ai
assert 'AX_AIPlanChunk(b,strategy,plan_budget)' in ai

# Pass 2ax: the exact simulator must retain row-major traversal while using the
# already-known compact-board heights to skip guaranteed-empty upper work.
assert 'u8 top_y = AX_BOARD_H;' in ai
assert 'if (seeded)' in ai
assert 'AX_AI_FloodSim(seed_x0, seed_y0, color)' in ai
assert 'for (sy = top_y; sy < AX_BOARD_H; ++sy)' in ai
assert 'AX_AI_MarkAdjacentGarbage(top_y);' in ai
assert 's8 top = (s8)(AX_BOARD_H - h[x]);' in ai
assert 'for (y = (s8)AX_BOARD_H - 1; y >= top; --y)' in ai

# Pass 2ay exact-cascade hot path: the first resolve step is seeded only from
# the proposed pair on an already-stable board, 4+ groups mark themselves
# during flood, and clear removal is folded into compression. The overlay
# same-group test must use the overlay flood's actual visited mask.
assert 'AX_MaskTest(ax_work_bits,p1)' in ai
assert 'ax_ai_sim[first0] |= AX_AI_CLEAR_MARK;' in ai
assert 'AX_AI_FloodSim(seed_x0, seed_y0, color)' in ai
assert 'if (v & AX_AI_CLEAR_MARK)' in ai
assert 'Fold clear removal and hard-garbage normalization into gravity' in ai

# Pass 2az: exact cascades are sliced at settled-board boundaries so chain
# depth no longer multiplies peak frame cost. The inter-frame simulation is
# nibble-packed because the 90-byte hot board still aliases compositor RAM.
assert '#define AX_AI_PACKED_CELLS (AX_CELL_COUNT / 2u)' in ai
assert 'static u8 ax_ai_heavy_sim[AX_AI_PACKED_CELLS];' in ai
assert 'AX_AI_SaveHeavySim();' in ai and 'AX_AI_LoadHeavySim();' in ai
assert 'static u8 AX_AI_ResolveStep' in ai
assert 'One call performs at most one match/garbage/compress generation.' in ai
assert 'if (!AX_AI_EvaluateHeavyStep(b,x,rot,level,&sc)) return 0u;' in ai

# Pass 2ba: the exact simulator uses a transient 90-entry packed x/y FIFO in
# Mode 3 scratch, removing per-component 15-byte clears and row-search loops.
assert '#define ax_ai_queue' in ai
assert 'static u8 ax_ai_queue[AX_CELL_COUNT];' in ai
assert 'ax_ai_queue[0] = (u8)((sy << 3u) | sx);' in ai
assert 'while (head < tail)' in ai
assert 'AX_AI_ZeroBytes(ax_work_pending_rows, AX_BOARD_H)' not in ai

# Pass 2bc: normal queue refreshes are player-local and the timing build has
# two coarse in-render boundaries to distinguish board/HUD cost from center FX.
assert 'AX_TIMING_PHASE_RENDER_COMMON' in render or 'AX_TIMING_PHASE_RENDER_COMMON' in Path('amoebax_timing.h').read_text()
assert 'AX_TimingCheckpoint(AX_TIMING_PHASE_RENDER_COMMON' in render
assert 'AX_TimingCheckpoint(AX_TIMING_PHASE_RENDER_CENTER' in render
assert 'u8 queue_live = (u8)(ax_center_state == AX_CENTER_QUEUE' in render
assert 'if (!changed) continue;' in render
assert 'if (!queue_live && ax_center_state != AX_CENTER_CLEAN) AX_ClearCenter();' in render

# Pass 2bd: attack-orb presentation is tile-aligned and uses a dedicated AVR
# four-tile compositor fast path; render-tail timing checkpoints isolate
# particles from the orb.
assert 'AX_AttackFxSnapCoord' in render
assert 'AX_BlitAttackOrbAligned' in render
assert 'AX_TIMING_PHASE_RENDER_PARTICLES' in render or 'AX_TIMING_PHASE_RENDER_PARTICLES' in Path('amoebax_timing.h').read_text()
assert 'AX_TIMING_PHASE_RENDER_ATTACK' in render or 'AX_TIMING_PHASE_RENDER_ATTACK' in Path('amoebax_timing.h').read_text()
assert 'AX_TimingCheckpoint(AX_TIMING_PHASE_RENDER_PARTICLES' in render
assert 'AX_TimingCheckpoint(AX_TIMING_PHASE_RENDER_ATTACK' in render
