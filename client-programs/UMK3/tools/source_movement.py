"""UMK3 MKJOY/MKSTAT/MKGUYS movement, quantized only at the viewport boundary."""
import json
import struct

VELOCITY = -0x88000  # MOVES.H: -SCY(0xa0000)
GRAVITY = 0x6ccc    # MOVES.H: SCY(0x8000)
ANGLE_VELOCITY = 0x33333  # MKJOY do_flip: SCX(0x40000), superjumps disabled
RUN_VELOCITY = 0x66666
WALK_Q12 = (0x2ccc, 0x2999, 0x2666, 0x2800, 0x2999, 0x2999, 0x2666, 0x2999)  # Kano, Sub-Zero, Sonya, Liu, Sektor, Cyrax, Stryker, Smoke
BACK_Q12 = 0x1ccc
JUMP_VOICE_BASE = 86


def jump_audio():
    from source_run import voice_group
    from source_object_flags import function
    for file,name in (('MKJOY.C','do_flip'),('MKSTAT.C','do_jump_up')):
        body=function(file,name)
        assert body.index('group_sound(1);')<body.index('flight_call('),name
    rule=voice_group('gs_jump')
    assert [i for i,v in enumerate(rule['voices']) if v is None]==[5], 'Audit silent jump groups before changing the AVR gate'
    return dict(**rule,silent_group=5,base=JUMP_VOICE_BASE)


def landing_audio(executable):
    from source_combat import check_executable
    from source_object_flags import function
    check_executable(executable)
    for name in ('jump_up_land_jsrp','angle_jump_land_jsrp'):
        assert 'tsound(0x18);' in function('MKSTAT.C',name)
    pattern=struct.pack('<8H',348,349,346,353,354,403,0x8194,0x8195)
    assert executable.count(pattern)==1
    offset=executable.index(pattern)
    assert offset-2048+0x80010000==0x800974e0
    assert struct.unpack_from('<H',executable,offset+24*2)[0]==0x8086
    return dict(source_call='tsound(0x18)',triple_table='0x800974e0',sequence=134,
        event='RSND_FS3',clip=84,source_label='TS_FEET_LAND (undefined in supplied header)',
        authority='MKSTAT landing routines and supplied executable triple_sndtab entry24',
        routing='Existing general-effects lane; protects the announcer, mono mixer')


def flight(initial_fraction=0):
    y = initial_fraction
    velocity = VELOCITY
    rows = []
    while not rows or y >> 16 < 0:
        velocity += GRAVITY
        y += velocity
        rows.append(y)
    return rows


def trajectory(initial_fraction=0):
    return [y >> 16 for y in flight(initial_fraction)]


def export(out, executable):
    # The disc is MK3; compare common walking data, but UMK3 source is the
    # gameplay authority. In particular, do not import MK3's longer freeze.
    pattern = struct.pack('<hhhhhh', 5, 0x2ccc, 5, 0x2666, 5, 0x2666)
    table = executable.find(pattern)
    assert table >= 2048 and executable.find(pattern, table+1) < 0
    entries = struct.unpack_from('<'+'hh'*15, executable, table)
    assert tuple(entries[c*2+1] for c in (0, 4, 1, 13, 7, 8, 5, 14)) == WALK_Q12
    rows = trajectory()
    assert len(rows) == 40 and min(rows) == -81 and rows[-1] == 8
    # export_psx stores flight()'s 16.16 Y per field in SPI (PSX_JUMP_TABLE).
    header = ['/* UMK3 movement; gravity precedes position in MKINIT/MKOBJ. */',
              '#pragma once',
              '#define PSX_JUMP_VELOCITY %dL' % VELOCITY,
              '#define PSX_JUMP_GRAVITY %dL' % GRAVITY,
              'static const u16 psx_walk_q12['+str(len(WALK_Q12))+'] PROGMEM={'+','.join(map(str,WALK_Q12))+'};',
              '#define PSX_BACK_Q12 %d'%BACK_Q12,
              '#define PSX_ANGLE_VELOCITY %dL'%ANGLE_VELOCITY,
              '#define PSX_RUN_VELOCITY %dL'%RUN_VELOCITY]
    (out/'psx_movement_assets.h').write_text('\n'.join(header)+'\n')
    report = dict(authority='UMK3 source',source=['MOVES.H:UP_VEL/UP_GRAV/ANGLE_GRAV',
        'MKJOY.C:do_flip/angle_jump_call/JOY_RUN','MKSTAT.C:do_jump_up/jump_up_land_jsrp/angle_jump_land_jsrp',
        'MKGUYS.C:get_walk_info_f/get_walk_info_b','MKINIT.C:main loop','MKOBJ.C:gravity_n_bounds/display_object_lists'],
        disc_walk_table=hex(table-2048+0x80010000),jump_y=rows,jump_fixed=flight(),zero_fraction_flight_fields=40,
        repeated_jumps="ground_player retains Y fraction: flight is 39 or 40 fields",
        landing_fields=dict(up=6,angle=3),post_landing_stance_entry_fields=1,angle_entry='one native forward/backward walking field before angle_scan from standing',angle_velocity=ANGLE_VELOCITY,run_velocity=RUN_VELOCITY,
        walk_velocity=[v<<4 for v in WALK_Q12],back_velocity=BACK_Q12<<4,
        coordinate_conversion='native 16.16 x / 2 to logical Q4, retaining the low 13 bits',
        jump_audio=jump_audio(),
        landing_audio=landing_audio(executable),
        limitations='Jump entry voices, source-script poses and ordinary/controlled soft landing callbacks are scheduled. Human directional-jump whooshes use the original player-specific samples and source callback wakes, with idle-lane priority. Other process ordering and native clock rollover details require audit. Native signed stage bounds/camera, body repell and reaction subpixels are implemented.')
    (out/'movement.json').write_text(json.dumps(report,indent=2)+'\n')
    return report
