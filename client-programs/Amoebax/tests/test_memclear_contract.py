from pathlib import Path

game = Path("amoebax_game.c").read_text()
ai = Path("amoebax_ai.c").read_text()
inp = Path("amoebax_input.c").read_text()

assert "volatile u8 *dst" in game
assert "AX_SMALL_CLEAR(b->clear_rows, AX_BOARD_H);" in game
assert "AX_SMALL_CLEAR(b->resolve_rows, AX_BOARD_H);" in game
assert "AX_SMALL_CLEAR(ax_work_bits, AX_MASK_BYTES);" in game
assert "memset(b->clear_rows" not in game
assert "memset(b->resolve_rows" not in game
assert "AX_AI_ZeroBytes(ax_work_bits, AX_MASK_BYTES);" in ai
assert "AX_AI_ZeroBytes(ax_work_group_bits, AX_MASK_BYTES);" not in ai
assert "memset(" not in ai
assert '::: "r0"' in inp
print("amoebax AVR clear/asm contract: OK")

assert "AX_SAFE_SMALL_CLEAR" not in game
assert "AX_SAFE_SMALL_CLEAR" not in ai
assert "#define AX_SMALL_CLEAR(dst,count) memset" not in game
assert "#define AX_AI_SMALL_CLEAR(dst,count) memset" not in ai
