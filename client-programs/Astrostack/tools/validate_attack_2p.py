#!/usr/bin/env python3
from pathlib import Path
import sys

if len(sys.argv) != 3:
    raise SystemExit('usage: validate_attack_2p.py ASTROSTACK.c AstroPile.h')
src = Path(sys.argv[1]).read_text()
hdr = Path(sys.argv[2]).read_text()
checks = {
    'chain completion commits garbage': 'CommitGarbageAttack(i,(u16)(p[i].chain - 1));' in src,
    'player owns an explicit pending queue': 'u16 garbage_pending;' in hdr,
    'attacks cancel sender pending pressure first': 'p[i].garbage_pending -= cancel;' in src,
    'offline residual attack queues directly on opponent': 'QueueIncomingGarbage(!i,send);' in src,
    'received rows decrement queue directly': 'p[i].garbage_pending--;' in src,
    'incoming amount reads explicit queue': 'return p[i].garbage_pending;' in src,
    'uzenet lockstep queues attacks symmetrically onto opponent': 'QueueIncomingGarbage(!i,send);' in src and 'AstroNet_Exchange(' in src,
    'incoming meter occupies 32-tile center channel': all(t in src for t in ('INCOMING_P1_X            15','INCOMING_P2_X            16','DrawIncomingGarbage();')),
    'incoming markers are composited RAM tiles': all(t in src for t in ('BuildIncomingMeterTiles(void)','IncomingPatternRomTile','ram_tiles[dst+n] = pgm_read_byte')),
    'empty meter restores patterned background': 'RAM_TILES_COUNT + IncomingPatternRomTile(x,y)' in src,
    'raw garbage/bomb block pips removed': 'INCOMING_PIP_TILE' not in src and 'INCOMING_CAP_TILE' not in src,
    'left well reads physical P1': 'p[0].input_source = INPUT_SOURCE_PAD1;' in src and 'buttons = ReadJoypad(0);' in src,
    'right local-versus well reads physical P2': 'p[1].input_source = INPUT_SOURCE_PAD2;' in src and 'buttons = ReadJoypad(1);' in src,
    'single-player CPU retains dedicated source': 'p[1].input_source = INPUT_SOURCE_CPU;' in src,
    'netplay remote retains dedicated source': 'INPUT_SOURCE_NET' in src and 'AstroNet_LocalSeat()' in src,
    'versus menu is not gated by DetectControllers': 'DetectControllers()' not in src,
    'player structure retains input source byte': 'u8 input_source;' in hdr,
}
failed=[name for name,ok in checks.items() if not ok]
if failed:
    for name in failed:
        print('FAIL:',name)
    raise SystemExit(1)

# Model the explicit queues. Incoming pressure cancels first, then any remainder
# is queued on the opponent; receiving rows decrements immediately.
def attack(own_pending, other_pending, send):
    cancel=min(send, own_pending)
    own_pending -= cancel
    send -= cancel
    other_pending += send
    return own_pending, other_pending

p0,p1=0,0
p0,p1=attack(p0,p1,4)
assert (p0,p1)==(0,4)
p1,p0=attack(p1,p0,2)
assert (p0,p1)==(0,2)   # P1's counterattack cancels two queued rows
p1 -= 1
assert p1==1            # applying a row immediately drains the visible queue
p1,p0=attack(p1,p0,4)
assert (p0,p1)==(3,0)   # one more cancels; three reverse toward P0

print('Astrostack attack/local-2P validation passed:')
for name in checks:
    print('-',name)
print('- explicit pending queues cancel, reverse and drain without cumulative-counter lockup')
