"""Stryker's grenades: MKZAP bomb33, swat_bomb_proc and bomb_call.

The supplied MK3.EXE gives the grenade (25,27) from his object point, a
level speed of SCX(0x80000), -SCY(0x30000) or -SCY(0x60000) upward and
SCY(0x6000) of gravity after each move. projectile_flight_call never tests
the floor: a grenade that strikes nothing falls on below it until
proj_onscreen_test finds it off the screen's side.
"""
import struct
from source_combat import check_executable

SPEED=0x66666               # set_proj_vel(SCX(0x80000),4)
LIFT=(-0x28ccc,-0x51999)    # low (do_proj_swat_bomb_lo) and high
GRAVITY=0x5199              # bomb_call: SCY(0x6000)
OFFSET=(25,27)              # bomb33 adjust_xy_a5
ROWS=64                     # fields per variant; 320 pixels take 50


def verify(executable):
    base=check_executable(executable)
    def word(a):return struct.unpack_from('<I',executable,a-base+2048)[0]
    checks={
        0x8006a14c:0x34050019,0x8006a1b0:0x34050018, # zap ids of the two wrappers
        0x8006a1d4:0xac6204c0,                       # high wrapper sets the variant word
        0x8006a274:0x34050000|OFFSET[0],0x8006a27c:0x34060000|OFFSET[1],
        0x8006a318:0x3c03fffd,0x8006a324:0x34637334, # low lift
        0x8006a328:0x3c03fffa,0x8006a330:0x3463e667, # high lift
        0x8006a338:0x3c050006,0x8006a33c:0x34a56666, # speed
        0x8006a348:0x34060004,                       # animation rate
        0x8006a374:0x34050010,                       # strike row 0x10
        0x8006a3dc:0x24420000|GRAVITY,
    }
    for a,v in checks.items():assert word(a)==v,(hex(a),hex(word(a)),hex(v))
    # projectile_jumps 0x19/0x1a.
    assert word(0x80096ee4+25*4)==0x8006a1a0 and word(0x80096ee4+26*4)==0x8006a13c
    return {hex(a):hex(v) for a,v in checks.items()}


def path(ground,lift):
    """Per field after release: (dy, x shift 0)."""
    y=(OFFSET[1]-ground)<<16;vy=lift;rows=[]
    for _ in range(ROWS):
        before=y>>16;y+=vy;vy+=GRAVITY
        rows.append(((y>>16)-before,0))
    assert all(-128<=d<128 for d,_ in rows)
    return rows


def export(out,fighter,allocate,after):
    """Allocated straight after Cyrax's bomb path (ending at after), so one
    base address and a row number reach both."""
    paths=[path(fighter.ground,lift) for lift in LIFT]
    address=allocate(b''.join(b''.join(struct.pack('<bB',*r) for r in p).ljust(ROWS*2,b'\0') for p in paths))
    assert address==after
    return dict(path=address,rows=ROWS,fields=[len(p) for p in paths],paths=paths,speed=SPEED,ground=fighter.ground)
