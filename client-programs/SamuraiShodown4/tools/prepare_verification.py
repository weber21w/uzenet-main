"""Build the request file for the independent Snes9x decompressor."""
import json,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
records=json.loads((ROOT/'build/streams/manifest.json').read_text())
(ROOT/'build/stream-requests.bin').write_bytes(b''.join(struct.pack('<II',r['source'],r['bytes']) for r in records))
