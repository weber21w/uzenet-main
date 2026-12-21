"""Standing punch cursor paths from MKJOY.C and the supplied MK3 executable.

ANI_JUMP can enter the other punch's script. A repeat follows that resulting
cursor, rather than restarting the initial animation or rechecking throws.
"""
import struct
from source_combat import check_executable, CHARACTERS, script

# State bits: logical LP=1, second hand=2, loop entry=4, cross entry=8.
# State 6/7 are unused; keep direct-indexed SPI slots to save AVR flash.
PROGRAMS = {
    0: (14, 0), 1: (15, 0), 2: (14, 1), 3: (15, 1),
    4: (14, 2), 5: (15, 2),
    8: (15, 6), 9: (14, 6), 10: (15, 5), 11: (14, 5),
}


def recover(exe, fighters):
    base = check_executable(exe)
    # JOY_HP/LP start rates, five sleeps, second LP's actual strike #2,
    # punch_sleep's one-field sleep, last-button comparison and facing check.
    checks = {
        0x8004e574: 0x3405000e, 0x8004e5a4: 0x34040003,
        0x8004e5e4: 0x34040005, 0x8004e6f4: 0x34040005,
        0x8004e8ac: 0x8c44000c, 0x8004e8d0: 0x34040005,
        0x8004e9ac: 0x8c440008, 0x8004e9c8: 0x34050002,
        0x8004f6cc: 0x34040001, 0x8004f704: 0x14440007,
        0x8004f724: 0x0c00a0bc,
    }
    for a, value in checks.items():
        assert struct.unpack_from('<I', exe, a-base+2048)[0] == value, hex(a)
    actors = []
    for character, fighter in zip(CHARACTERS, fighters):
        programs = []
        for state, (animation, part) in PROGRAMS.items():
            low, second = state & 1, bool(state & 2)
            startup = script(fighter, animation, part, 3)
            retract = script(fighter, 14+low, 4 if second else 3, 2)
            assert len(startup) == 3 and all(t == 3 and not dx and not flip for _, t, dx, flip in startup)
            assert len(retract) == (1 if second else 2)
            assert all(t == 2 and not dx and not flip for _, t, dx, flip in retract)
            poses = [p for p, ticks, _, _ in startup for _ in range(ticks)]
            poses += [startup[-1][0]] * 5
            poses += [p for p, ticks, _, _ in retract for _ in range(ticks)]
            programs.append(dict(state=state, animation=animation, part=part,
                low=low, second=second, strike=2 if second or not low else 3,
                start=9, end=14, first_interrupt=10, last_interrupt=14,
                length=len(poses), poses=poses,
                repeat=low | (4 if second else 2),
                cross=8 | (1-low) | (0 if second else 2)))
        actors.append(dict(character=character, programs=programs))
    return dict(authority='UMK3 MKJOY.C and verified MK3 executable instructions',
        source=['MKJOY.C:JOY_HI_PUNCH/JOY_LO_PUNCH/punch_sleep/get_last_button',
                'MKANI.C:do_next_a9_frame/find_part2/mframew',
                'MKSONY.C:stack_switch_bits', 'MKINIT.C:swtab/main loop',
                'MKOS.C:process_create/process_dispatch'],
        checks={hex(a): hex(v) for a, v in checks.items()}, fighters=actors,
        limitations='Native punch branches and scripts; inherited contact dispatch, camera/world edges and sprite priority still require parity work.')
