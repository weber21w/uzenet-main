#!/usr/bin/env python3
"""Apply the runtime motor voice volume to decoded unsigned 8-bit previews."""
from __future__ import annotations

import argparse
import wave
from pathlib import Path


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument('--preview-dir', type=Path, required=True)
    parser.add_argument('--volume', type=int, default=48)
    args = parser.parse_args()
    if not 0 <= args.volume <= 255:
        parser.error('--volume must be between 0 and 255')
    for tier in ('low', 'medium', 'high'):
        source = args.preview_dir / f'engine-{tier}_2bit_preview.wav'
        target = args.preview_dir / f'engine-{tier}_game_preview.wav'
        with wave.open(str(source), 'rb') as wav:
            if wav.getnchannels() != 1 or wav.getsampwidth() != 1:
                raise SystemExit(f'{source}: expected mono unsigned 8-bit PCM')
            params = wav.getparams()
            pcm = wav.readframes(wav.getnframes())
        scaled = bytes(max(0, min(255, 128 + round((sample - 128) * args.volume / 255)))
                       for sample in pcm)
        with wave.open(str(target), 'wb') as wav:
            wav.setparams(params)
            wav.writeframes(scaled)


if __name__ == '__main__':
    main()
