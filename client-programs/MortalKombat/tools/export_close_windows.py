"""Export measured close-strike contact windows separately from selection range."""
import json
from pathlib import Path

O=Path(__file__).resolve().parents[1]/'build/actors'
assets=json.loads((O/'assets.json').read_text())
windows=[]
for f,name in enumerate(assets['fighters']):
    records=json.loads((O/f'close-window-{name}.json').read_text())['records']
    row=[]
    for kind,record in enumerate(records):
        start=record['first_contact'];end=record['last_entry']
        reach=record['reach_source_pixels']//2
        assert start==assets['close_rules'][f][kind][0]
        assert 0<=start<=end<assets['close_rules'][f][kind][2]
        assert record['first_miss_source_pixels']==record['reach_source_pixels']+1
        assert 20<=reach<=64
        row.append([start,end,reach])
    windows.append(row)
(O/'close_windows.h').write_text('/* Standing native target; half-scale reach, whole source fields. */\nstatic const u8 mk_close_windows[7][2][3] PROGMEM={'+','.join('{'+','.join('{'+','.join(map(str,w))+'}' for w in row)+'}' for row in windows)+'};\n')
assets['close_windows']=windows
(O/'assets.json').write_text(json.dumps(assets,indent=2))
print(windows)
