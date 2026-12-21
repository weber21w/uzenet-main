"""One fixed-record SD file; individual room files remain export/test oracles."""
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]/'default/combat'
rooms=json.loads((ROOT/'route.json').read_text())['rooms']
assert rooms==list(range(256))
size=None
with (ROOT/'WORLD.DAT').open('wb') as f:
    for room in rooms:
        raw=(ROOT/f'R{room:02X}.DAT').read_bytes()
        if size is None:size=len(raw)
        assert len(raw)==size
        f.write(raw)
(ROOT/'world.stamp').write_text(f'{len(rooms)} rooms, {size} bytes per room\n')
print('Packed WORLD.DAT:',256*size,'bytes')
