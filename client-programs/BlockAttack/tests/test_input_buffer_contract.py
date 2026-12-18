from pathlib import Path

root = Path(__file__).resolve().parents[1]
main = (root / "main.c").read_text()
game = (root / "ba_game.c").read_text()

assert "#define BA_ACTION_BUFFER_FRAMES 4u" in main
assert "BA_CaptureInput(&ba_input1" in main
assert "state->swap_buffer = BA_ACTION_BUFFER_FRAMES" in main
assert "BA_MANUAL_RAISE_INTERRUPTED" in main
assert "BA_MANUAL_RAISE_BLOCKED_PRESS" in main
assert "BA_GameTrySwitchAtCursor(g)" in main
assert "BA_GameGarbageRiseLocked(g)" in main
assert "else if (state->push_buffer != 0u)" not in main
assert "BA_DiscardActionInput(&ba_input1)" in main
assert "u8 BA_GameTrySwitchAtCursor" in game
assert "u8 BA_GameTryPushLine" in game
print("input buffering contract: ok")
