"""Input corpora for continuous native AI/world source-clock execution."""
from timed_actions_vectors import cases as previous_cases


def cases(rom,suite):
    if suite in ('services','players','actions'):
        return previous_cases(rom,suite)
    if suite=='ai':
        from ai_vectors import cases as ai_cases
        from check_ai import FUNCTIONS
        rows=[]
        for name,kind,actor,arg,before,video,pads in ai_cases(rom):
            # Start with every public root and both reviewed dispatch tables.
            if not (name.startswith('entry-') or name.startswith('dispatch-') or name.startswith('actor-state-')):
                continue
            state=bytearray(before);state[0xd3]=0;state[0xe2]=1
            if name=='entry-3':
                # A raw shared-dispatch entry requires its own reviewed table.
                state[0x5e:0x60]=rom.prg[0x72c6:0x72c8]
            rows.append(dict(name=name,entry=FUNCTIONS[kind][0],a=arg if FUNCTIONS[kind][2]=='a' else 0xa5,
                x=actor,y=actor if len(FUNCTIONS[kind])>3 else arg,carry=0,
                before=bytes(state),pads=bytes([pads[0],pads[1],0,pads[2]]),events=[]))
        return rows
    if suite=='world':
        from py65.devices.mpu6502 import MPU
        from runtime_reference import call
        rows=[]
        for mode in range(3):
            for level in range(8):
                initial=bytearray(2048);initial[0]=0x88;initial[1]=0x1e
                initial[0x7af]=mode;initial[0x7b0]=level;initial[0xe2]=1
                before,view,*_=call(MPU,rom,0x9a00,0x9a13,initial,bytes(2084),bytes(3))
                for root in (0x9a43,0x9a52):
                    state=bytearray(before);state[0x9c]=1;state[0xd3]=0
                    # The source control tail itself returns on this flag.
                    # Wait loops and interrupt eligibility remain unmodified.
                    rows.append(dict(name=f'world-{mode}-{level}-{root:04x}',entry=root,
                        a=0xa5,x=0,y=0,carry=0,before=bytes(state),
                        video=view+bytes(256),pads=bytes(4),events=[]))
        return rows
    raise ValueError(suite)
