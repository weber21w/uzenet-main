"""Read-only native CPU observation; the original trace ABI stays unchanged."""
import ctypes as C
import struct

FIELDS = ('kind','pc','address','value','cycles','line','a6','d0','d5','d7',
          'counter','video','hp','pair0','pair1','vx0','vx1','gate')
EXTRA = ('d1','d2','d3','d4','d6','a0','a1','a2','a3','a4','a5','a7')

class ReferenceTrace:
    def __init__(self, core, pcs=(), writes=()):
        self.core = core
        core.retro_mk_trace_data.restype = C.c_void_p
        core.retro_mk_trace_extra_data.restype = C.c_void_p
        core.retro_mk_trace_watch_reset()
        for pc in pcs: assert core.retro_mk_trace_watch_pc(pc)
        for first,last in writes: assert core.retro_mk_trace_watch_write(first,last)
        core.retro_mk_trace_enable(1)

    def clear(self): self.core.retro_mk_trace_clear()

    def rows(self):
        core = self.core
        n = core.retro_mk_trace_count()
        assert n < 65536, 'Observation buffer overflow'
        base = struct.iter_unpack('<18I', C.string_at(core.retro_mk_trace_data(), n*72))
        extra = struct.iter_unpack('<12I', C.string_at(core.retro_mk_trace_extra_data(), n*48))
        return [dict(zip(FIELDS+EXTRA, b+e)) for b,e in zip(base,extra)]

    def stop(self): self.core.retro_mk_trace_enable(0)

def normalized_state(core):
    """Exclude declared host pointers, retaining every emulated state byte."""
    state = C.create_string_buffer(core.retro_serialize_size())
    assert core.retro_serialize(state,len(state))
    core.retro_mk_state_pointer_offsets.restype = C.c_void_p
    n = core.retro_mk_state_pointer_count()
    assert n == 56
    offsets = struct.unpack('<56I', C.string_at(core.retro_mk_state_pointer_offsets(),224))
    result = bytearray(state.raw)
    for offset in offsets: result[offset:offset+C.sizeof(C.c_void_p)] = bytes(C.sizeof(C.c_void_p))
    return bytes(result)
