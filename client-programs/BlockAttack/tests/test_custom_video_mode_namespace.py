from pathlib import Path

root = Path(__file__).resolve().parents[1]
make = (root / "default/Makefile").read_text()
defh = (root / "kernel_patch/blockattackMode20/videoMode.def.h").read_text()

assert "CUSTOM_VIDEO_MODE_PATH := blockattackMode20" in make
assert "-DVIDEO_MODE_PATH=$(CUSTOM_VIDEO_MODE_PATH)" in make
assert "BA_BLOCKATTACK_VIDEO_MODE 1" in defh
assert '"blockattackMode20/videoMode20.s"' in defh
assert '"blockattackMode20/videoMode20.c"' in defh
assert '"blockattackMode20/videoMode20.h"' in defh
assert not (root / "kernel_patch/videoMode20").exists()
print("custom video-mode namespace validation: PASS")
