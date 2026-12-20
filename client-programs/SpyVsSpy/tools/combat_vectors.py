"""Combat inputs only; expected effects execute original instructions."""
from transition_vectors import cases as transition_cases


def cases(rom):
    base=transition_cases(rom)[0];rows=[]
    def add(name,kind,actor=0,patch=None):
        b=bytearray(base[4]);b[0x8b]=1;b[0xbe]=1;b[0xe5]=15
        b[0x8c]=0;b[0x8d]=5;b[0x8e]=16
        for a in (0,32):
            for p,v in ((0x26,0),(0x29,0),(0x2a,0),(0x2e,0),(0x2f,0),(0x30,0),
                        (0x34,0),(0x37,0),(0x38,24),(0x422,0)):
                b[a+p]=v
        b[0x1e]=112;b[0x3e]=120;b[0x1f]=64;b[0x3f]=64
        if patch:
            for p,v in patch.items():b[p]=v
        rows.append((name,kind,actor,0,bytes(b),base[5],base[6]))
    for kind in range(22):add(f'entry-{kind}',kind)
    for anchor in (0,127,128,255):
        for value in range(256):
            for actor in (0,32):add(f'side-{actor}-{anchor}-{value}',3,actor,patch={0x1e:value,0x3e:anchor})
            add(f'vertical-{anchor}-{value}',9,patch={0x1f:value,0x3f:anchor})
            for width in (16,24,32):
                add(f'horizontal-{anchor}-{value}-{width}',11,patch={0x1e:value,0x3e:anchor,0x8e:width,0x8d:0x81})
    for value in range(256):
        add(f'horizontal-width-{value}',11,patch={0x8e:value,0x8d:value^255})
        add(f'reach-{value}',10,patch={0x8c:value,0x8d:value*73&255,0x8e:value^255})
    for actor in (0,32):
        other=actor^32
        for value in range(256):
            add(f'hit-flags-{actor}-{value}',8,actor,patch={actor+0x34:value,actor+0x26:value|0x20})
            add(f'start-flags-{actor}-{value}',2,actor,patch={actor+0x34:value,actor+0x26:value^255,
                actor+0x29:(0,14,15)[value%3],actor+0x37:0 if value&4 else 7})
            add(f'phase-flags-{actor}-{value}',17,actor,patch={actor+0x34:value,actor+0x2e:(value>>2)&3,
                actor+0x37:(value>>4)&1,actor+0x26:1})
            add(f'arm-view-{actor}-{value}',18,actor,patch={0x8b:value,actor+0x26:1})
            add(f'strike-counter-{actor}-{value}',19,actor,patch={actor+0x2e:value,actor+0x34:0x80})
            add(f'actor-gate-{actor}-{value}',1,actor,patch={actor+0x422:value,actor+0x34:0x83,
                actor+0x26:5,other+0x26:0x20})
            add(f'hurt-flags-{actor}-{value}',12,actor,patch={other+0x26:value,actor+0x34:0xc3})
            add(f'weapon-amount-{actor}-{value}',16,actor,patch={other+0x29:value})
            for weapon in (0,14,15):
                add(f'health-{actor}-{weapon}-{value}',15,actor,
                    patch={actor+0x38:value,other+0x29:weapon,actor+0x2a:1,0xe5:value&15})
        for attack,width in ((4,16),(8,32),(16,24)):
            for dx in (-width,-width+1,0,width,width+1):
                for dy in (-5,-4,0,4,5):
                    add(f'hit-edge-{actor}-{attack}-{dx}-{dy}',8,actor,
                        patch={actor+0x34:2,actor+0x26:attack,0x1e:112,0x3e:112+dx,0x1f:64,0x3f:64+dy})
        for held in (0,1,2,3,6,7,13,255):
            for enemy_held in (0,1,2,3,6,7,13,255):
                add(f'knockout-case-{actor}-{held}-{enemy_held}',15,actor,
                    patch={actor+0x38:0,actor+0x2a:held,other+0x2a:enemy_held})
        for busy in (0,1,27,28,127,128,255):
            for kind in (4,5,6,7,12,20):
                add(f'busy-{kind}-{actor}-{busy}',kind,actor,
                    patch={actor+0x37:busy,actor+0x26:0xff,actor+0x34:0xc3,other+0x26:0x20})
    for phase in (0,1,2,3,0x80,0x81,0x82,0x83,0xc0,0xc2):
        for upper_weapon in (0,14,15):
            for lower_weapon in (0,14,15):
                for upper_gate,lower_gate in ((0,0),(0x80,0),(0,0x80)):
                    add(f'both-{phase}-{upper_weapon}-{lower_weapon}-{upper_gate}-{lower_gate}',0,
                        patch={0x29:upper_weapon,0x49:lower_weapon,0x422:upper_gate,0x442:lower_gate,
                               0x26:0x25,0x46:0x25,0x34:phase,0x54:phase^0x80,0x2e:2,0x4e:2,
                               0x38:2,0x58:6,0x2a:1,0x4a:0})
    return rows
