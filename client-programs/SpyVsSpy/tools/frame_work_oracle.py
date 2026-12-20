"""Original-ROM work reference with full source NMI effects at frame waits.

This models explicit native scheduler yields, not original interrupt phases or
TAS frame alignment. APU status input is zero, as in the enclosing work check;
waveform and device-counter equivalence remain outside this CPU/video proof.
"""
import struct
import mainloop_oracle
from check_ppu import PRIORITY


def frame_service(MPU, rom, before, nt, palette, registers):
    bus=mainloop_oracle.ActionBus(rom,before,nt+palette+registers,bytes(3),0)
    cpu=MPU(memory=bus,pc=0x7000)
    cpu.p=0x20;cpu.sp=0xfd
    cpu.nmi()
    assert cpu.pc==0x8066
    for _ in range(100000):
        cpu.step()
        if cpu.pc==0x7000:break
    else:raise AssertionError('Original frame NMI did not return')
    selected=next((bit for bit in PRIORITY if before[7]&bit),0)
    result=bytes([bus.mask])+struct.pack('<H',bus.address)+bytes([selected])
    return bytes(bus[:2048]),bytes(bus.nametables),bytes(bus.palette),result,bus.writes


def reference(*args, **kwargs):
    # Reuse the established instruction/work/pad oracle, replacing only its
    # explicit wait adapter. Each checker has its own Python process.
    previous=mainloop_oracle.video_reference
    frames=kwargs.pop('frame_records',None)
    def service(*parameters):
        result=frame_service(*parameters)
        if frames is not None:
            ram,nt,palette,registers,_=result
            frames.append((ram,nt+palette+registers))
        return result
    mainloop_oracle.video_reference=service
    try:return mainloop_oracle.reference(*args,**kwargs)
    finally:mainloop_oracle.video_reference=previous
