"""Device events only. Expected behavior comes from unchanged Mesen headers."""
import random
import struct


def cases():
    rows=[]
    def op(label,kind,addr=0,value=0,cycles=0):rows.append((label,struct.pack('<BHBH',kind,addr,value,cycles)))
    def reset(label):op(label+'/reset',0)
    def write(label,addr,value):op(label,1,addr,value)
    def advance(label,cycles):op(label,3,cycles=cycles)
    def status(label,bus=0):op(label,2,value=bus)
    reset('abi');write('abi/write',0x4015,15);status('abi/status');advance('abi/advance',1)
    # Every register byte and every length-table/enable/halt channel mapping.
    for address in range(0x4000,0x4014):
        for value in range(256):
            label=f'register-{address:04x}-{value}';reset(label)
            write(label+'/enable',0x4015,15);advance(label+'/settle',3)
            write(label+'/write',address,value);status(label+'/pending')
            advance(label+'/commit',1);status(label+'/committed',value)
    for value in range(256):
        label=f'enable-{value}';reset(label);write(label+'/all',0x4015,15)
        for address in (0x4003,0x4007,0x400b,0x400f):write(label+'/length',address,0x18)
        advance(label+'/commit',4);write(label+'/mask',0x4015,value);status(label+'/read',value)
    # All NTSC step edges and both modes, with read-clear and write parity.
    for mode in (0,0x40,0x80,0xc0):
        for parity in (0,1):
            for edge in (0,1,2,3,4,7456,7457,7458,14912,14913,14914,22370,22371,22372,29827,29828,29829,29830,29831,37280,37281,37282,37283,65535):
                label=f'frame-{mode}-{parity}-{edge}';reset(label)
                advance(label+'/parity',parity);write(label+'/mode',0x4017,mode)
                advance(label+'/write-delay',3+parity)
                advance(label+'/edge',edge);status(label+'/read')
                status(label+'/same-clock');advance(label+'/one',1);status(label+'/next-clock')
                advance(label+'/two',1);status(label+'/after-clear')
    # Counter reloads and halt changes on either side of every half-frame edge.
    for channel in range(4):
        for halt in (0,1):
            for length in (0,0x18,0xf8):
                for edge in (14911,14912,14913,14914,29827,29828,29829,29830):
                    for operation in ('reload','halt','enable','frame-reset'):
                        label=f'race-{channel}-{halt}-{length}-{edge}-{operation}';reset(label)
                        write(label+'/enable',0x4015,15)
                        write(label+'/halt',0x4000+4*channel,(0x80 if channel==2 else 0x20)*halt)
                        write(label+'/length',0x4003+4*channel,length)
                        advance(label+'/initial',3);advance(label+'/edge',edge)
                        if operation=='reload':write(label+'/change',0x4003+4*channel,0x28)
                        elif operation=='halt':write(label+'/change',0x4000+4*channel,(0x80 if channel==2 else 0x20)*(1-halt))
                        elif operation=='enable':write(label+'/change',0x4015,15^(1<<channel))
                        else:write(label+'/change',0x4017,0x80)
                        for step in range(5):
                            status(label+f'/read-{step}');advance(label+f'/tick-{step}',1)
    # Realistic mixed transactions plus forced resets near terminal IRQ clocks.
    rng=random.Random(0x4015cd06)
    for scenario in range(48):
        reset(f'mixed-{scenario}')
        for step in range(96):
            label=f'mixed-{scenario}-{step}'
            action=rng.randrange(8)
            if action<4:write(label,0x4000+rng.randrange(20),rng.randrange(256))
            elif action==4:write(label,0x4015,rng.randrange(16))
            elif action==5:write(label,0x4017,rng.randrange(256))
            elif action==6:status(label,rng.randrange(256))
            else:advance(label,rng.choice((0,1,2,3,4,7,7457,14913,29830,65535)))
    for address in (0,0x2000,0x3fff,0x4014,0x4016,0x4018,0x4100,0xffff):
        write(f'unsupported-{address}',address,0xff)
    return rows
