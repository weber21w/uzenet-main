"""Original header-derived audio inputs and complete source-generated timelines."""
from audio_oracle import reference


def cases(rom):
    from py65.devices.mpu6502 import MPU
    rows=[];video=bytes(2084);pads=bytes(3)
    def original(pc,state,argument=0):
        return reference(MPU,rom,(pc,'header',None,'a'),0,argument,state,video,pads,apu_seed=0)[0]
    cold=bytearray(2048);cold[0],cold[1]=0x88,0x1e
    base=original(0xcd33,bytes(cold));base=original(0xcd3d,base,1)
    def add(label,kind,x=0,argument=0,patch=None,seed=0,state=None):
        b=bytearray(base if state is None else state)
        if patch:
            for p,v in patch.items():b[p]=v
        rows.append((label,kind,x,argument,bytes(b),video,pads,seed))
    for kind in range(19):add(f'entry-{kind}',kind,argument=1 if kind==18 else 0)
    for value in range(256):
        add(f'counter-status-{value}',1,patch={0xdf:value,0xd8:value,0xd9:255-value,0xdd:value},seed=value)
        add(f'tick-demo-{value}',0,patch={0xe2:value})
        add(f'tick-flags-{value}',0,patch={0xd3:value,**{0x763+i:1 for i in range(5)},**{0xd8+i:2 for i in range(5)}},seed=value)
        add(f'tick-ending-noise-{value}',0,patch={0xd3:0,0x7e2:1,0x7e3:value,0xdd:1})
        for ch in range(5):
            add(f'list-gate-{ch}-{value}',2+ch,patch={0x763+ch:value})
            add(f'list-cursor-{ch}-{value}',2+ch,patch={0x763+ch:0,0x768+ch:value})
            common={0xd3:1<<ch,0xc9+ch*2:0,0xca+ch*2:6,0x763+ch:0,0xd8+ch:0,
                    **{0x600+i:0x11 if i%2==0 else 3 for i in range(256)}}
            add(f'note-timer-{ch}-{value}',7+ch,patch={**common,0xd8+ch:value})
            add(f'note-cursor-{ch}-{value}',7+ch,patch={**common,0x763+ch:value})
        for kind,ch in ((12,0),(13,1),(14,2),(15,4)):
            add(f'pitch-note-{ch}-{value}',kind,argument=value)
            add(f'pitch-octave-{ch}-{value}',kind,argument=0x11,patch={0x75e+ch:value})
            mask={0:0x782,1:0x784,2:0x783,4:0x786}[ch]
            add(f'pitch-mask-{ch}-{value}',kind,argument=0x21,patch={mask:value})
        add(f'emit-music-{value}',16,x=value,patch={0xdf:0})
        add(f'emit-effect-{value}',17,x=value)
        add(f'emit-gate-{value}',16,x=(value&3)*4,patch={0xdf:value})
    # Original note terminators, low-byte-only pointer terminators and shared
    # source override bits; these are inputs, not native-derived expectations.
    for ch in range(5):
        add(f'note-end-{ch}',7+ch,patch={0xd3:1<<ch,0xc9+ch*2:0,0xca+ch*2:6,0x763+ch:255,0x6ff:0,0xd8+ch:0})
        for flags in (0,1,2,4,8,16,32,64,128,255):
            add(f'note-override-{ch}-{flags}',7+ch,patch={0xd3:flags,0xc9+ch*2:0xa0,0xca+ch*2:0xd3,0xd8+ch:0})
        add(f'list-low-terminator-{ch}',2+ch,patch={0xbf+ch*2:0,0xc0+ch*2:6,0x600:0xfe,0x601:0,0x763+ch:0,0x768+ch:0,0xd3:255})
    # Every explicit tick executes original instructions. Batch sixteen ticks
    # to compare complete state and ordered requests without huge host overhead.
    for kind,commands,mask in (('music',range(2),15),('effect',range(15),16)):
        for command in commands:
            state=original(0xcd33 if kind=='music' else 0xcd3d,bytes(cold),command)
            frame=0
            while state[0xd3]&mask:
                assert frame<20000,(kind,command,'Unterminated source sequence')
                add(f'{kind}-{command}-ticks-{frame}',18,argument=16,state=state)
                state=reference(MPU,rom,(0xcd06,'ticks',None,'ticks'),0,16,state,video,pads,apu_seed=0)[0]
                frame+=16
    return rows
