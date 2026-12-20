from pathlib import Path

root = Path(__file__).resolve().parents[1]
main = (root / "main.c").read_text()
assert "#define BA_INPUT_REPEAT_DELAY 20u" in main
assert "#define BA_INPUT_REPEAT_RATE 1u" in main
assert "return (u8)(*held > BA_INPUT_REPEAT_DELAY);" in main
assert "ba_input_repeat_lut" not in main
print("classic TA cursor DAS/repeat contract: immediate, 20-frame delay, then every frame")
