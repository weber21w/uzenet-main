#!/usr/bin/env python3
"""Structural regression for Pass 50's line-safe hazard overlay SPI path."""
from pathlib import Path
import re

root=Path(__file__).resolve().parents[1]
world=(root/'world.c').read_text()
config=(root/'megalemmings_config.h').read_text()
run=(root/'host'/'run_tests.sh').read_text()

m=re.search(r'#define\s+UL_HAZARD_ANIM_MAX_RUNS\s+(\d+)u',config)
assert m and int(m.group(1))==497, 'compact hazard run cap is not 497'
start=world.index('void World_DrawHazardAnimation(')
end=world.index('\nu8 World_LoadLevel(',start)
body=world[start:end]
body_code=re.sub(r'/\*.*?\*/','',body,flags=re.S)
assert 'hazardSeqStart(' in body_code and 'hazardSeqEnd();' in body_code
assert 'hazardSeqInto(' in body_code
assert 'spiRead(' not in body_code and 'SpiRamReadInto(' not in body_code, 'overlay reopened ordinary SPI reads'
assert 'SpiRamSeqReadStart' in world and 'SpiRamSeqReadInto' in world and 'SpiRamSeqReadEnd' in world
assert 'verify_pass50_hazard_spi.py' in run
assert 'hazardSeqInto(&rowCount,1u)' in body_code and '*2u' in body_code, 'compact row-stream consumer missing'
print('PASS: hazard overlay uses one sequential SPI transaction; compact 497-run row stream')
