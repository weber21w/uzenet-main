from pathlib import Path
root = Path(__file__).resolve().parents[1]
main = (root / 'main.c').read_text()
game = (root / 'ba_game.c').read_text()
hdr = (root / 'ba_game.h').read_text()
assert '#define BA_SIM_HZ 60u' in hdr
assert '#define BA_FRAMELENGTH 3u' in hdr
assert '#define BA_START_DELAY_FRAMES 180UL' in hdr
assert 'static u32 ba_frame_tick;' in main
assert 'ba_frame_tick++;' in main
assert 'ba_frame_frac' not in main
assert 'ba_tick_ms' not in main
assert 'g->ticks += 10UL' not in game
assert 'g->ticks++' in game
assert 'while (new_tick > g->ticks)' in game
assert 'nr_stops' not in game and 'nr_stops' not in hdr
assert 'BA_ServiceActivePanels(g);' in game
assert 'nr_fell_down' not in game and 'nr_fell_down' not in hdr
assert 'BA_CLASSIC_POP_INTERVAL_FRAMES 8u' in hdr
assert 'BA_CLASSIC_SWAP_FRAMES 4u' in hdr
assert 'BA_CLASSIC_HOVER_FRAMES 9u' in hdr
print('native 60 Hz timing contract: one simulation frame per frontend frame')
