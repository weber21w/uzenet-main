from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
main = (ROOT/'main.c').read_text()
ai = (ROOT/'amoebax_ai.c').read_text()
game = (ROOT/'amoebax_game.c').read_text()
mk = (ROOT/'default/Makefile').read_text()
render_h = (ROOT/'amoebax_render.h').read_text()

assert 'static u8 ax_ai_level=5u;' in main
assert 'ax_ai_level<9u' in main
assert 'ax_ai_level>1u' in main
assert 'ax_match.winner==0u' in main and 'ax_match.winner==1u' in main
assert 'ai_level > 9u ? 9u' in game
assert 'AX_AIStrategyLevel' in ai
assert 'interval=(u8)(12u-level);' in ai
assert '#define ax_ai_sim (&ram_tiles[' in ai
assert 'static u8 ax_ai_plan_height' not in ai
assert 'AX_RenderPrepareScratch();' in main
assert 'void AX_RenderPrepareScratch(void);' in render_h
assert '-Wl,--relax' in mk
assert '-DAX_USER_RAM_TILES=$(USER_RAM_TILES)' in mk
print('columns/adaptive contract: ok')

# Pass 2aw: all transient AI/game flood workspace shares the already-reserved
# Mode 3 compositor scratch.
game_h = (ROOT/'amoebax_game.h').read_text()
assert '#define AX_WORK_SCRATCH_BASE' in game_h
assert '#define ax_work_bits' in game_h
