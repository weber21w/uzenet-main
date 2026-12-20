"""Host-only original 6502 calls at the runtime's explicit service boundaries.

Video-only waits match the current adapters. Source work/NMI/audio timing is
not represented by this routine-state oracle. Original ROM stays unchanged.
"""
import struct
from check_graphics import GraphicsBus
from check_ppu import reference as video_reference


def call(MPU,rom,start,stop,state,video,pads,argument=None):
    bus=GraphicsBus(rom,state,video,pads)
    cpu=MPU(memory=bus)
    cpu.pc,cpu.a,cpu.x,cpu.y,cpu.p,cpu.sp=start,0xa5 if argument is None else argument,0,0,0x20,0xfd
    bus[0x1fe:0x200]=[255,0x6f]
    waits=samples=0
    for _ in range(3000000):
        waiting=(cpu.pc in (0xfe56,0xfedc) or
                 cpu.pc in (0x8284,0x828c,0xcb11,0xc683,0xc6d4,0xc6dc) and bus[7] or
                 cpu.pc==0x910a and bus[0x81] or cpu.pc==0x8ff2 and bus[7]&8 or
                 cpu.pc==0x829e and bus[0x84])
        if waiting:
            registers=bytes([bus.mask])+struct.pack('<H',bus.address)+bytes([bus.last_request])
            after,nt,palette,registers,_=video_reference(MPU,rom,bytes(bus[:2048]),bytes(bus.nametables),bytes(bus.palette),registers)
            bus[:0x160],bus[0x200:2048]=after[:0x160],after[0x200:]
            bus.nametables[:],bus.palette[:]=nt,palette
            bus.mask,bus.address,bus.last_request=registers[0],int.from_bytes(registers[1:3],'little'),registers[3]
            waits+=1
        if cpu.pc==0x80a6:samples+=1
        cpu.step()
        if cpu.pc==stop:
            registers=bytes([bus.mask])+struct.pack('<H',bus.address)+bytes([bus.last_request])
            return bytes(bus[:2048]),bytes(bus.nametables)+bytes(bus.palette)+registers,waits,samples
    raise AssertionError(('Source boundary not reached',hex(start),hex(stop),hex(cpu.pc)))


def flush(MPU,rom,state,video):
    count=0
    while state[7]:
        state,nt,palette,registers,_=video_reference(MPU,rom,state,video[:2048],video[2048:2080],video[2080:])
        video=nt+palette+registers;count+=1
        assert count<=8
    return state,video[:2080]+bytes([state[1]])+video[2081:],count
