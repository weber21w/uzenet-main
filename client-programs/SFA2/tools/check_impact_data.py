"""Verify every generated impact-table byte in the linked AVR flash image."""
import hashlib,json,re
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/audio-fifo'
header=(ROOT/'fifo_display/impact_data.h').read_text()
meta=json.loads((OUT/'assets.json').read_text());binary=(OUT/'WALK.DAT').read_bytes()
symbols={n:meta['fighter_tables_offset']+v['offset'] for n,v in meta['fighter_tables'].items()}
count=0;total=0
for name,body in re.findall(r'static const (?:NormalImpact|uint8_t) (\w+)\[\d+\] NORMAL_STORAGE = \{(.*?)\};',header,re.S):
    data=bytes(map(int,re.findall(r'\d+',body)))
    address=symbols[name]
    assert binary[address:address+len(data)]==data,name
    count+=1;total+=len(data)
assert count==7 and total>1526
report=dict(passed=True,arrays_verified=count,spi_bytes_verified=total,rom_sha256=hashlib.sha256((OUT/'SFA2.uze').read_bytes()).hexdigest())
(OUT/'impact-data-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(report)
