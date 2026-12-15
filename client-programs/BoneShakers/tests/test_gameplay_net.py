#!/usr/bin/env python3
"""Exercise the actual game state machine and simulation with confirmed pads."""
from pathlib import Path
import argparse
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--capture", type=Path, help="also save actual game menu framebuffers as PNGs")
parser.add_argument("--sanitize", action="store_true", help="also check native framebuffer memory access with AddressSanitizer")
args = parser.parse_args()
if args.capture:
    args.capture.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory(prefix="boneshakers-gameplay-") as tmp:
    binary = Path(tmp) / "gameplay-test"
    subprocess.run([
        "cc", "-std=gnu99", "-O1", "-g", "-Wall", "-Wextra", "-fsigned-char",
        "-Wno-unused-function", "-Wno-sign-compare", "-Wno-unused-const-variable",
        *( ["-fsanitize=address", "-fno-omit-frame-pointer"] if args.sanitize else [] ),
        "-I", str(root / "tests/stubs"),
        str(root / "tests/gameplay_net_test.c"), "-o", str(binary),
    ], check=True)
    test_env = os.environ.copy()
    if args.sanitize:
        # This suite uses static game buffers. Disable the unrelated leak scan,
        # which cannot run in ptrace-based sandboxes, while retaining ASAN's
        # stack/global/heap bounds and use-after-free checks.
        test_env["ASAN_OPTIONS"] = test_env.get("ASAN_OPTIONS", "") + ":detect_leaks=0"
    subprocess.run([str(binary)] + ([str(args.capture)] if args.capture else []), check=True, env=test_env)
if args.capture:
    from PIL import Image
    for pgm in args.capture.glob("*.pgm"):
        with Image.open(pgm) as frame:
            frame.resize((512, 256), Image.Resampling.NEAREST).save(pgm.with_suffix(".png"))
    print(f"Saved menu captures to {args.capture.resolve()}")
