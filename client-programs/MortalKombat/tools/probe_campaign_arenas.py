"""Record natural source campaign arena progression; never patch stage/ladder RAM."""
import ctypes as C
import json
import struct
from pathlib import Path
from capture_reference import capture

ROOT = Path(__file__).resolve().parents[1]
NAME = 'campaign-arenas'
folder = ROOT / 'build' / NAME
events = [dict(start=f, end=f+2, buttons=[3]) for f in (960, 1100, 1360, 2200)]
capture(start=2400, end=2401, output=NAME, inputs=events, six_button=True)
(folder/'initial.state').write_bytes((folder/'final.state').read_bytes())

def experiment(core, advance, saved, device):
    core.retro_get_memory_data.argtypes = [C.c_uint]
    core.retro_get_memory_data.restype = C.c_void_p
    mem = core.retro_get_memory_data(2)
    def r(a): return int.from_bytes(C.string_at(mem+a, 2), 'little')
    def w(a, v): C.memmove(mem+a, struct.pack('<H', v), 2)
    trace = []
    previous = None
    for t in range(36000):
        # Win through real attacks. Leave zero health untouched so KO/round
        # transitions remain under the source game's control.
        w(0xcab6, 120)
        if 0 < r(0xcbb6) <= 120:
            w(0xcbb6, 1)
            w(0xcb48, 442)
            w(0xcc48, 458)
        advance([1] if t % 20 < 3 else [])
        row = [r(a) for a in (0xaaba, 0xaac4, 0xaabc, 0xcb80, 0xcc80)]
        if row != previous:
            trace.append([t, *row])
            previous = row
            (folder/'trace.json').write_text(json.dumps(trace, indent=2))
            print(t, row, flush=True)
        if r(0xcc80)==8 and r(0xaabc)==5:
            break
    (folder/'trace.json').write_text(json.dumps(trace, indent=2))
    # Completed native setups in this deterministic input run (not the brief
    # arena increments between a win and the next opponent's initialization).
    frames = [0,1622,3482,6342,8222,10042,12982,14942,17422,20422,22789,24304]
    rows = [next(row for row in trace if row[0] == f) for f in frames]
    assert [row[1] for row in rows] == list(range(1,13))
    assert [row[3] for row in rows] == [0,1,2,3,4,5,0,1,2,5,5,5]
    mapping = [0,3,4,2,5,1,6]
    result = dict(source_rom_sha256='666f6c9e28cc04e5903bdc6b3f4872a3ffe62029edd7f713c3ab56cf245fb3f5',
                  method='Real attack wins with health and X positions patched; arena and ladder addresses untouched',
                  columns=['frame','match_1_based','ladder','native_arena','player','opponent'],
                  rows=rows, native_arenas=[row[3] for row in rows],
                  internal_arenas=[mapping[row[3]] for row in rows])
    (folder/'arena-order.json').write_text(json.dumps(result, indent=2))
    print(json.dumps(result))

capture(end=0, start=999999, output=NAME, resume=folder/'initial.state',
        six_button=True, experiment=experiment)
