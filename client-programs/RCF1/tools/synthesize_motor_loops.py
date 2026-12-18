#!/usr/bin/env python3
"""Generate subtle, loopable 8-bit square-wave motor tiers for RC Pro-Am.

The output raw files use unsigned 8-bit PCM at 15720 Hz, matching the source
rate consumed by build_m18_fused_adpcm.py. The WAVs are 16-bit previews.
"""
from __future__ import annotations

import argparse
import math
import wave
from pathlib import Path

SOURCE_RATE = 15720
DURATION_S = 1.0
TIERS = (("low", 126), ("medium", 189), ("high", 252))


def synthesize(frequency: int) -> bytes:
    count = int(SOURCE_RATE * DURATION_S)
    result = bytearray(count)
    for n in range(count):
        t = n / SOURCE_RATE
        # A small periodic phase wobble and commutator-like tremolo add some
        # life to the toy-motor buzz while keeping each one-second loop exact.
        phase = (math.pi / 2.0) + 2.0 * math.pi * frequency * t + 0.025 * math.sin(2.0 * math.pi * 3.0 * t)
        fundamental = 1.0 if math.sin(phase) >= 0.0 else -1.0
        overtone = 1.0 if math.sin(2.0 * phase + 0.6) >= 0.0 else -1.0
        tremolo = 0.88 + 0.12 * math.sin(2.0 * math.pi * 9.0 * t)
        sample = 128.0 + 22.0 * tremolo * (0.78 * fundamental + 0.22 * overtone)
        result[n] = max(0, min(255, int(round(sample))))
    return bytes(result)


def write_preview(path: Path, pcm: bytes) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), "wb") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(2)
        wav.setframerate(SOURCE_RATE)
        pcm16 = bytearray()
        for value in pcm:
            sample = (value - 128) * 256
            pcm16.extend(int(sample).to_bytes(2, "little", signed=True))
        wav.writeframes(pcm16)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--raw-dir", type=Path, required=True)
    parser.add_argument("--preview-dir", type=Path, required=True)
    args = parser.parse_args()
    args.raw_dir.mkdir(parents=True, exist_ok=True)
    args.preview_dir.mkdir(parents=True, exist_ok=True)
    for name, frequency in TIERS:
        pcm = synthesize(frequency)
        (args.raw_dir / f"engine-{name}.raw").write_bytes(pcm)
        write_preview(args.preview_dir / f"engine-{name}_source.wav", pcm)
        print(f"{name}: {frequency} Hz square-wave motor, {len(pcm)} samples")


if __name__ == "__main__":
    main()
