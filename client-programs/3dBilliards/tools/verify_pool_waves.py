#!/usr/bin/env python3
"""Keep the compact wavetable byte-identical to the stock SFX waveforms."""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]


def samples(path):
    return bytes(int(value, 16) for line in path.read_text().splitlines()
                 if '.byte' in line for value in re.findall(r'0x([0-9a-fA-F]{2})', line))


stock = samples(ROOT / 'kernel/data/sounds.inc')
compact = samples(ROOT / 'pool_waves.inc')
assert len(stock) == 2560 and compact == stock[512:1280]
print('Compact SFX waves verified: exact stock waves 2/3/4, 1792 ROM bytes saved')
