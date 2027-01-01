"""Initialize a linked C model's immutable cache as the real loader does.

Only the full emulator checks actual loading. Arithmetic/getter models start
at a function boundary and seed these bytes from that ROM's embedded front
bank; no expected results are taken from the cache.
"""
import json
from functools import lru_cache
from pathlib import Path

@lru_cache(None)
def image(path):
    path=Path(path);m=json.loads((path/'runtime-rules.json').read_text())
    data=(path/'FRONT.DAT').read_bytes()[m['front_offset']:m['front_offset']+m['bytes']]
    assert len(data)==m['bytes'] and 0<len(data)<=512
    return data

def seed(cpu,symbols,path):
    if 'runtime_rules' in symbols:
        data=image(str(Path(path).resolve()));a=symbols['runtime_rules']&65535
        assert 256<=a and a+len(data)<=4096
        cpu.mem[a:a+len(data)]=data
