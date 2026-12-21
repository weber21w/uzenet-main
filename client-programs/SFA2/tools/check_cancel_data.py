"""Verify the recovered cancel windows in the linked AVR flash image."""
import hashlib,json,re
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/audio-fifo'
header=(ROOT/'fifo_display/cancel_data.h').read_text()
data=bytes(map(int,re.search(r'NORMAL_STORAGE=\{([^}]+)\}',header)[1].split(',')))
symbols={p[-1]:int(p[0],16) for line in (OUT/'SFA2-walk.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
meta=json.loads((OUT/'assets.json').read_text());binary=(OUT/'WALK.DAT').read_bytes()
symbols={n:meta['fighter_tables_offset']+v['offset'] for n,v in meta['fighter_tables'].items()}
address=symbols['normal_special_window']
assert len(data)==12 and binary[address:address+12]==data
report=dict(passed=True,spi_bytes_verified=12,rom_sha256=hashlib.sha256((OUT/'SFA2.uze').read_bytes()).hexdigest())
(OUT/'cancel-data-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(report)
