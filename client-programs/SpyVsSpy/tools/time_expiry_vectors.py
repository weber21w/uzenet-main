"""Inputs only; expiry expectations execute original ROM instructions."""
from transition_vectors import cases as transition_cases


def cases(rom):
    base=transition_cases(rom)[0];rows=[]
    def add(name,kind,actor=0,patch=None,seed=0):
        b=bytearray(base[4]);b[0x7b]=0;b[0xe2]=0;b[0xe0]=5;b[0x9c]=0
        b[0x5e:0x60]=bytes([0x1b,0xd2]);b[0xa3:0xa7]=bytes([0x3b,0xa0,0xb7,0xa1])
        b[0x9d:0x9f]=bytes([1,1])
        for a in (0,32):
            for p,v in ((0x26,0),(0x2e,0),(0x2f,0),(0x30,1),(0x37,0),(0x39,0),(0x3a,2)):b[a+p]=v
        if patch:
            for p,v in patch.items():b[p]=v
        rows.append((name,kind,actor,0,bytes(b),base[5],base[6],seed))
    for kind in range(12):add(f'entry-{kind}',kind)
    for actor in (0,32):
        for value in range(256):
            add(f'mark-flags-{actor}-{value}',1,actor,{actor+0x1d:value,actor+0x39:0})
            add(f'mark-phase-{actor}-{value}',1,actor,{actor+0x1d:0x84,actor+0x39:value})
            add(f'remove-phase-{actor}-{value}',2,actor,{actor+0x39:value})
            add(f'remove-busy-{actor}-{value}',2,actor,{actor+0x39:8,actor+0x37:value})
            add(f'tick-phase-{actor}-{value}',3,actor,{actor+0x39:value})
            add(f'tick-counter-{actor}-{value}',3,actor,{actor+0x39:0x10,actor+0x3a:value,0x7af:2})
            if value&1:add(f'end-gate-{actor}-{value}',5,actor,{actor+0x1d:value})
            add(f'mode-gate-{actor}-{value}',4,actor,{actor+0x1d:0x81,0x7af:value})
            add(f'other-gate-{actor}-{value}',8,actor,{0x39:value&0xdf,0x59:value&0xdf})
        for held in (0,1,2,5,6,9,12,13):
            for view in (0,1,2):
                add(f'expire-{actor}-{held}-{view}',0,actor,
                    {actor+0x1d:0x84,actor+0x2a:held,0x8b:view,0xbe:view})
        for other_done in (0,0x20):
            add(f'full-delay-{actor}-{other_done}',3,actor,
                {actor+0x39:0x10,(actor^32)+0x39:other_done,actor+0x3a:1,actor+0x1d:0x80})
        add(f'end-activated-{actor}',5,actor,{actor+0x1d:0x80})
        add(f'other-activated-{actor}',8,actor,{(actor^32)+0x39:0x20})
        for value in (0,1,2,3,7,15,31,63,127,128,255):
            add(f'caption-owner-{actor}-{value}',7,actor,{0xbb:value})
    # Stage tests include simultaneous action requests and interactions between
    # combat, inhibition, poison, action records, death/expiry and projection.
    for upper in range(1,28):
        for lower in (1,16,20,25,26,27):
            add(f'stage-actions-{upper}-{lower}',11,patch={0x37:upper,0x57:lower},seed=10)
    for value in range(256):
        add(f'stage-flags-{value}',11,patch={0x1d:value,0x3d:value^255,0x39:0x40,0x59:0x40},seed=10)
    for actor in (0,32):
        for view in (0,1,2):
            add(f'stage-expire-{actor}-{view}',11,patch={actor+0x1d:0x84,0x8b:view,0xbe:view},seed=10)
    from py65.devices.mpu6502 import MPU
    from time_expiry_oracle import reference
    spec=(0x9b39,'spy_gameplay_stage_9b39',None)
    for mask in (1,2,3):
        add(f'stage-timeline-{mask}-0',11,patch={0x1d:0x84 if mask&1 else 0x80,
            0x3d:0x84 if mask&2 else 0x80,0x7af:0},seed=10)
        row=rows[-1]
        for step in range(1000):
            after,video,_,_,_,_,_,_=reference(MPU,rom,spec,0,0,row[4],row[5],row[6],
                                             extra_waits=(0xdd7e,),apu_seed=10)
            if after[0x9c]==255:break
            assert step<999,('Original expiry timeline did not finish',mask)
            row=(f'stage-timeline-{mask}-{step+1}',11,0,0,after,video,row[6],10)
            rows.append(row)
    return rows
