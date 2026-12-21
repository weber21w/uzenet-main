"""SCUS_94201 normal attacks, following MKJOY/MKSTAT/MKCOMBO and MKANI.

Keep the original process sleeps as data. Expand scripts offline for the reused
AVR combat loop rather than porting the PS1 process scheduler. Executable
addresses are checked against source call arguments, not guessed from pictures.
"""
import hashlib
import struct
from source_moves import EXE_SHA256

STRIKE_TABLES = 0x8009a998
CHARACTERS = (0, 4, 1, 13, 7, 8, 5, 14)  # Kano, Sub-Zero, Sonya, Liu Kang, Sektor, Cyrax, Stryker, Smoke, in port order.
# Engine kind, native animation, native strike, startup rate, active checks,
# miss/hit/block hold, miss/hit/block retract rate, startup/retract script part.
NORMALS = (
    ('high-punch', 14, 2, 3, 6, (0,0,0), (2,2,2), 0, 3),
    ('low-punch', 15, 3, 3, 6, (0,0,0), (2,2,2), 0, 3),
    ('high-kick', 17, 0, 1, 6, (0,12,12), (3,3,3), 0, 1),
    ('low-kick', 18, 1, 1, 6, (0,12,12), (3,3,3), 0, 1),
    # The 10/32/18 sleeps are followed by a do/while victim-height check
    # which always sleeps at least once, even when the victim is grounded.
    ('uppercut', 11, 8, 2, 1, (11,33,19), (4,4,4), 0, 1),
    ('roundhouse', 21, 13, 3, 3, (0,10,10), (4,4,4), 0, 1),
    ('crouch-high-kick', 9, 6, 3, 5, (8,16,16), (4,4,4), 0, 1),
    # JOY human-opponent base; runtime adds four fields against a CPU opponent.
    ('crouch-low-kick', 10, 7, 2, 2, (6,6,6), (2,2,2), 0, 1),
    ('elbow', 16, 15, 1, 5, (0,10,10), (3,3,3), 0, 1),
    ('knee', 19, 14, 1, 1, (0,15,15), (6,6,6), 0, 1),
    ('sweep', 20, 4, 3, 1, (0,6,6), (5,6,6), 0, 1),
    ('crouch-punch', 8, 5, 3, 1, (0,0,0), (3,3,3), 0, 1),
)


def part_start(fighter, animation, part):
    """MKANI find_part2 scans words to END, without executing earlier parts."""
    pos = fighter.u32(animation*4)
    for _ in range(part):
        for _ in range(512):
            value = fighter.u32(pos)
            pos += 4
            if not value:
                break
        else:
            raise ValueError('Unterminated animation part')
    return pos


def script(fighter, animation, part, speed):
    """Return frame/duration/root-X events, including ANI_NOSLEEP frames."""
    pos = part_start(fighter, animation, part)
    events, seen, dx, flip = [], set(), 0, 0
    for _ in range(512):
        if pos in seen:
            raise ValueError('Loop in a normal attack script')
        seen.add(pos)
        value = fighter.u32(pos)
        pos += 4
        if value == 0:
            return events
        if value == 1:
            pos = fighter.u32(pos)
        elif value == 2:
            flip ^= 1
        elif value in (3,4):
            operand = fighter.u32(pos); pos += 4
            x = struct.unpack('<h', struct.pack('<H', operand & 65535))[0]
            # MKANI truncates to integer PS1 pixels before viewport scaling.
            dx += int(x*80/100)*8
            if value == 4 and operand >> 16:
                raise ValueError('Unimplemented normal root-Y adjustment')
        elif value == 5:
            events.append((fighter.u32(pos), 0, dx, flip)); pos += 4; dx = 0
        elif value in (6,7,15):
            # Only sounds appear in the supported normal scripts.
            operand = fighter.u32(pos); pos += 4
            # 1 sweep_sounds, 4 rsnd_big_whoosh, 20 stsw_sound (Stryker's baton).
            if value == 6 and operand not in (1,4,20):
                raise ValueError(('Unimplemented normal animation callback',operand))
        elif value == 13:
            pass
        elif value <= 15:
            raise ValueError(('Unimplemented normal command', value))
        else:
            events.append((value, speed, dx, flip)); dx = 0
    raise ValueError('Unterminated normal animation')


def check_executable(executable):
    assert hashlib.sha256(executable).hexdigest() == EXE_SHA256
    base = struct.unpack_from('<I', executable, 24)[0]
    def word(address):
        return struct.unpack_from('<I', executable, address-base+2048)[0]
    # strike_check_a0's ochar-indexed STRKTBL lookup.
    assert word(0x8002dc2c) == 0x3c01800a
    assert word(0x8002dc30) == 0x2421a998
    # Actual MK3 routines match the GitHub MKSTAT.C striker calls. Values
    # cover active checks, startup rates, contact hold and retraction rates.
    expected = {
        0x8003e6f4: 0x340200a6,  # init_score: full strength 166, both bars/views
        0x8003e718: 0x34020030,  # init_score: full turbo 48
        0x800772bc: 0x34020006,  # kick2: six active checks
        0x800772f0: 0x3404000c,  # kick2: 12 on contact
        0x800772fc: 0x34050003,  # kick2: retract at 3
        0x80076e64: 0x34020003,  # roundhouse: three active checks
        0x80076e8c: 0x3404000a,  # roundhouse: hold 10
        0x80076e98: 0x34050004,  # roundhouse: retract at 4
        0x80076ed0: 0x34050003,  # sweep: startup rate 3
        0x80076eec: 0x34020001,  # sweep: one active check
        0x80076f14: 0x34040006,  # sweep: hit hold 6
        0x80076f20: 0x34050006,  # sweep: hit retract 6
        0x80076f24: 0x34050005,  # sweep: miss retract 5
        0x80077014: 0x34020005,  # crouch HK: five active checks
        0x8007709c: 0x34020002,  # crouch LK: two active checks
        0x8007711c: 0x34050002,  # uppercut: rate 2
        0x8007717c: 0x34040012,  # uppercut: blocked hold 18
        0x80077190: 0x34040020,  # uppercut: hit hold 32
        0x800771ac: 0x14400019,  # nonzero winner_status skips the whole wait
        0x800771b4: 0x34110610,  # frozen action escapes the wait
        0x800771b8: 0x34100203,  # hover action (outside supported roster)
        0x800771e0: 0x1051000b,  # test frozen after sleeping
        0x800771e8: 0x10500009,  # then hover
        0x80077204: 0x28630045,  # integer native distance <69, i.e. <=SCY(0x50)
        0x800771c0: 0x34040001,  # uppercut: mandatory victim-wait sleep 1
        0x8004ebf4: 0x34040008,  # JOY crouch HK: miss hold 8
        0x8004ebf8: 0x34040010,  # JOY crouch HK: hit/block hold 16
        0x8004ec0c: 0x34050004,  # JOY crouch HK: retract at 4
        0x8004ec58: 0x34040006,  # JOY crouch LK: human hold 6
        0x8004ec6c: 0x34050002,  # JOY crouch LK: retract at 2
        # MKSONY mk_vblank_int: (irq_tick*55)/60, compiled as shifts,
        # subtracts and signed division by the reciprocal 0x88888889.
        0x80025e08: 0x34848889,
        0x80025e0c: 0x000218c0,
        0x80025e10: 0x00621823,
        0x80025e14: 0x000318c0,
        0x80025e18: 0x00621823,
        0x80025e1c: 0x00640018,
        0x80025e24: 0x00001010,
        0x80025e28: 0x00431021,
        0x80025e2c: 0x00021143,
        0x80025e30: 0x00031fc3,
        0x80025e34: 0x00431023,
    }
    for address, instruction in expected.items():
        assert word(address) == instruction, (hex(address),hex(word(address)))
    return base


def recover(executable, fighters):
    base = check_executable(executable)
    def data(address, fmt):
        return struct.unpack_from(fmt, executable, address-base+2048)
    records = []
    for character, fighter in zip(CHARACTERS, fighters):
        table, = data(STRIKE_TABLES+character*4, '<I')
        normals = []
        for name, animation, strike, speed, active, holds, rates, first, last in NORMALS:
            if name=='roundhouse':
                speed, = data(0x80097b9c+character*2,'<H')
                assert 0<speed<8
            address, = data(table+strike*4, '<I')
            x,y,w,h,reaction,damage,flags = data(address, '<hhhhHHH')
            startup = script(fighter, animation, first, speed)
            # MKSTAT uppercut displays the first two pictures at one tick;
            # its last picture uses ANI_NOSLEEP and immediately becomes active.
            if name == 'uppercut':
                startup = [(p,1 if n<2 else t,dx,flip) for n,(p,t,dx,flip) in enumerate(startup)]
            retract = [script(fighter,animation,last,rate) for rate in rates]
            normals.append(dict(name=name,animation=animation,strike=strike,address=hex(address),
                box=[x,y,w,h],reaction=reaction>>8,block_reaction=reaction&255,
                damage=damage>>8,chip=damage&255,flags=flags,
                startup=startup,active=active,holds=holds,retract=retract))
        records.append(dict(character=character,strike_table=hex(table),normals=normals))
    return records
