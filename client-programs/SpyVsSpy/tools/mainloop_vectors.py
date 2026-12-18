"""Inputs from original setup and work histories; no native expected values."""
from runtime_reference import call
from mainloop_oracle import reference


def cases(rom):
    from py65.devices.mpu6502 import MPU
    rows=[];bases={}
    def add(label,kind,state,view,patch=None,pads=bytes(3)):
        b=bytearray(state)
        if patch:
            for p,v in patch.items():b[p]=v
        rows.append((label,kind,0,0,bytes(b),view,pads,10))
    for mode in range(3):
        for level in range(8):
            initial=bytearray(2048)
            initial[0],initial[1]=0x88,0x1e
            initial[0x7af],initial[0x7b0],initial[0xe2]=mode,level,1
            before,video,_,_=call(MPU,rom,0x9a00,0x9a13,initial,bytes(2084),bytes(3))
            before=bytearray(before);before[0xe2]=0
            add(f'{mode}-{level}-begin',0,before,video,{0xd3:0xff,0x0c:0xff})
            state,view,*_=reference(MPU,rom,(0x9a43,'begin','continuation'),0,0,before,video,bytes(3),extra_waits=(0xdd7e,),apu_seed=10)
            bases[mode,level]=(state,view)
            add(f'{mode}-{level}-iteration',1,state,view)
            add(f'{mode}-{level}-loop-return',2,state,view,{0x9c:1})
            # Source-derived histories keep world/AI/action state together.
            for step,pad in enumerate((0,1,1,4,4,8,8,2,2,0,0x80,0)):
                pads=bytes([pad,pad^0x0f if mode==2 else 0,0])
                add(f'{mode}-{level}-timeline-{step}',1,state,view,pads=pads)
                state,view,*_=reference(MPU,rom,(0x9a52,'iteration','continuation'),0,0,state,view,pads,extra_waits=(0xdd7e,),apu_seed=10)
    state,view=bases[2,0]
    for value in range(256):
        add(f'begin-music-{value}',0,state,view,{0xd3:value,0x0c:value})
        add(f'clock-{value}',1,state,view,{0x0c:value})
        if value&0x10==0:
            add(f'human-input-{value}',1,state,view,{9:value,10:value^0xef},bytes([value,value^0xef,0]))
    for upper in (0,1,2,3,0x7c,0x7e,0x80,0xff):
        for lower in (0,1,2,3,0x7c,0x7e,0x80,0xff):
            add(f'motion-flags-{upper}-{lower}',1,state,view,{0x26:upper,0x46:lower})
    for mode in range(3):
        state,view=bases[mode,0]
        add(f'demo-repeated-loop-{mode}',2,state,view,{0xe2:1},bytes(24*3)+bytes([16,0,0]))
        add(f'demo-pause-quit-{mode}',1,state,view,{0xe2:1},bytes([16,0,0]))
    state,view=bases[2,0]
    for actor in (0,32):
        add(f'expiry-last-{actor}',1,state,view,{actor+0x1d:0x80,actor+0x39:0x10,
            (actor^32)+0x39:0x20,actor+0x3a:1})
        add(f'winner-demo-{actor}',1,state,view,{actor+0x1d:0x88,0xe2:1})
    add('winner-local',1,state,view,{0x1d:0x88},bytes([0x80,0,0]))
    return rows
