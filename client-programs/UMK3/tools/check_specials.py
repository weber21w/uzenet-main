"""Physical command, contact, freeze and published projectile pixel checks."""
import json,struct
from pathlib import Path
import numpy as np
from PIL import Image
from source_projectiles import phase as native_phase

OUT = Path(__file__).resolve().parents[1]/'build/actors'


def exercise(api, symbols, reset, only=None):
    meta = json.loads((OUT/'specials.json').read_text())
    assets = (OUT/'MK.DAT').read_bytes()
    cases, pixel_frames = [], 0
    from native_fixture import Scene
    scene=Scene(api,symbols)
    def read(name, n=1):
        return scene.read(name,n)
    def num(name, n=1):
        return int.from_bytes(read(name, n), 'little')
    def write(name, values):
        scene.write(name,values)
    published_shots={}
    def frame():
        # Rendering and logic now run independently. Capture the source
        # object fields for the image being prepared, before later queued
        # process steps can advance a projectile during that image's draw.
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols["mk_world_clock_ready"]//2}');api.wait()
        published_shots.update(kind=read('mk_projectile',2),age=read('mk_projectile_age',2),face=read('mk_projectile_flip',2),
            x=struct.unpack('<hh',read('mk_projectile_x',4)),y=struct.unpack('<hh',read('mk_projectile_y',4)),camera=scene.camera()>>16)
        api.command('STEP_INTO')
        api.command(f'RUN_TO {symbols["mk_presented"]//2}')
        api.wait()
    def keys(value, fields=6):
        api.command(f'SET_INPUT 0 {value} 1000')
        api.frames(fields)
        # Rendering can batch simulation fields. Keep each command step held
        # until gameplay has sampled it, especially the neutral in F,F.
        ps1 = 0
        for raw, mapped in ((1,64),(2,128),(4,256),(8,2048),
                            (16,4096),(32,16384),(64,32768),(128,8192),
                            (256,32),(512,16),(1024,10),(2048,5)):
            if value & raw:
                ps1 |= mapped
        for _ in range(8):
            if num('mk_psx_buttons', 2) == ps1:
                return
            api.command('STEP_INTO')
            api.command(f'RUN_TO {symbols["mk_simulated"]//2}')
            api.wait()
        raise AssertionError(('physical command step not sampled',value,ps1,num('mk_psx_buttons',2)))
    def unpack(data, width, height):
        b = np.frombuffer(data, np.uint8).reshape(height, width//2)
        return np.stack((b >> 4, b & 15), axis=-1).reshape(height, width)
    def raster():
        return unpack(api.memory('SPIRAM', num('walk_front')*65536, 10240), 160, 128)
    def picture(path):
        p = np.frombuffer(read('walk_palette', 16), np.uint8).astype(int)
        colors = np.stack(((p & 7)*255//7, ((p >> 3) & 7)*255//7, (p >> 6)*85), axis=-1).astype(np.uint8)
        Image.fromarray(colors[raster()]).resize((640, 512), Image.Resampling.NEAREST).save(OUT/path)
    def clean(fighter, mirror):
        reset(fighter, mirror)
        write('mk_stage', [6])  # Static Soul Chamber: an independent erase reference.
        write('mk_camera', [48])
        write('mk_x', [112, 0] if mirror else [0, 112])
        for _ in range(4):
            frame()
        return raster()[46:84, 64:104].copy()
    def projectile_pixels(fighter):
        nonlocal pixel_frames
        record = next(q for q in meta['projectiles'] if q['engine_slot'] == fighter)
        count=record['frames']
        if not published_shots['kind'][0]:return
        assert published_shots['kind'][0]==fighter+1
        phase = native_phase(fighter,published_shots['age'][0],count)
        picture=record['pictures'][phase];width,height=picture['width'],picture['height']
        facing = published_shots['face'][0]
        address = picture['offset']+facing*width*height//2
        expected = unpack(assets[address:address+width*height//2], width, height)
        dx,dy=record['root_values'][phase]
        if facing:dx=-dx-width*2
        x = ((published_shots['x'][0]-published_shots['camera']+dx)//2) & ~1
        y = 114+int(published_shots['y'][0]*2/3)+dy
        left, right = max(0, x), min(160, x+width)
        if right <= left:
            return
        top,bottom=max(15,y),min(126,y+height)
        if bottom<=top:return
        expected = expected[top-y:bottom-y, left-x:right-x]
        actual = raster()[top:bottom, left:right]
        opaque = expected != 0
        assert opaque.any()
        assert np.array_equal(actual[opaque], expected[opaque]), (fighter, facing, phase, 'projectile pixels')
        pixel_frames += 1
    def opposing():
        clean(1, False)
        api.command('SET_INPUT 0 32 1000')
        api.command('SET_INPUT 1 32 1000')
        api.frames(6)
        api.command('CLEAR_INPUT 0')
        api.command('CLEAR_INPUT 1')
        keys(0, 3)
        api.command('SET_INPUT 0 66 1000')  # Back + HP, facing right.
        api.command('SET_INPUT 1 130 1000')  # Back + HP, facing left.
        simultaneous = False
        states=[]
        for _ in range(45):
            frame()
            simultaneous |= all(read('mk_projectile', 2))
            state=(list(read('mk_action',2)),list(read('mk_projectile',2)),list(read('mk_action_tick',2)),list(read('mk_x',2)),list(read('motion_history',4)))
            if not states or state!=states[-1]:states.append(state)
            if all(x == 36 for x in read('mk_psx_animation', 2)):
                api.command('CLEAR_INPUT 0')
                api.command('CLEAR_INPUT 1')
        assert simultaneous, ('opposing projectiles did not publish',states)
        assert read('mk_projectile', 2) == b'\0\0' and all(struct.unpack('<HH',read('mk_hits',4))),('native opposing knives must pass through and hit both fighters',list(read('mk_hits',4)))
    if only=='opposing':
        opposing()
        return dict(passed=True,cases=['opposing knives pass through and trade'])
    for fighter in ((5,) if only=='liu' else (1, 2, 3, 5)):
        for mirror in (False, True):
            before = clean(fighter, mirror)
            toward, away = (64, 128) if mirror else (128, 64)
            keys(toward if fighter == 5 else 32)
            keys(0, 3)
            # Restore a symmetric far fixture without changing sampled command
            # history. Erasure is checked at the actual final native camera.
            write('mk_camera',[48])
            write('mk_x',[112,0] if mirror else [0,112])
            write('position_fraction',[0,0])
            for _ in range(2):frame()
            before=raster()[46:84,64:104].copy()
            before_state=(num('mk_camera'),list(read('mk_x',2)))
            # Last direction and the physical attack arrive together.
            final = (away if fighter == 1 else toward) | (2 if fighter in (1, 5) else 1)
            api.command(f'SET_INPUT 0 {final} 1000')
            casts, shots, frozen, released = set(), 0, False, False
            contacts=[]
            for n in range(52):
                frame()
                casts.add(num('mk_psx_animation'))
                if not released and num('mk_psx_animation') == 36:
                    api.command('CLEAR_INPUT 0')
                    released = True
                if num('mk_projectile'):
                    assert num('mk_projectile') == fighter+1
                    projectile_pixels(fighter)
                    shots += 1
                    contacts.append(dict(age=num('mk_projectile_age'),x=int.from_bytes(read('mk_projectile_x',2),'little',signed=True),
                        actors=list(read('mk_x',2)),attack=struct.unpack('<4h',read('mk_attack_box',8)),
                        hurt=struct.unpack('<4h',read('mk_hurt_box',16)[8:]),target_action=read('mk_action',2)[1]))
                    if shots == 1 and not mirror:
                        picture(f'special-{fighter}.png')
                frozen |= read('mk_action', 2)[1] == 14
            assert 36 in casts, (fighter, mirror, 'cast not selected', casts)
            assert shots, (fighter, mirror, 'no published flight')
            assert num('mk_hits', 2) == 1, (fighter, mirror, 'projectile contact count',contacts)
            assert frozen if fighter == 2 else num('mk_damage', 4) >> 16 > 0
            assert num('mk_projectile') == 0
            after=raster()[46:84,64:104]
            expected_background=scene.background()[46:84,64:104]
            if not np.array_equal(expected_background,after):
                picture('projectile-erase-failure.png')
                changed=np.argwhere(expected_background!=after)
                raise AssertionError((fighter,mirror,'projectile erase',before_state,
                    (num('mk_camera'),list(read('mk_x',2))),list(read('mk_action',2)),
                    changed.min(axis=0).tolist(),changed.max(axis=0).tolist(),len(changed)))
            if fighter == 2:
                assert int.from_bytes(read('mk_damage',4)[2:],'little')==1,'ice must apply bar_reducer minimum damage'
                api.frames(240)
                assert read('mk_action', 2)[1] != 14, 'freeze did not expire'
            cases.append(dict(fighter=fighter, facing=int(mirror), move='projectile', pixel_frames=shots))
            # Rush command uses the same input path as normal combat.
            clean(fighter, mirror)
            if fighter==3:
                # Native square wave attacks at its raised plateau, above a
                # standing victim. Hold an elevated target for the command test.
                write('mk_action',[0,14]);write('mk_stun',[0,255]);write('mk_launch_height',[0,60])
            if fighter == 1:
                keys(256, 96)
                assert (num('mk_input_clock',2)-num('mk_lk_stamp',2))&65535>80
                api.command('CLEAR_INPUT 0')
            elif fighter == 2:
                api.command(f'SET_INPUT 0 {away|1|256|2048} 1000')
            else:
                keys(toward)
                keys(0, 3)
                api.command(f'SET_INPUT 0 {(away|2) if fighter==3 else (toward|512)} 1000')
            seen, hits, released = set(), 0, False
            for n in range(90):
                frame()
                seen.add(num('mk_psx_animation'))
                if not released and num('mk_psx_animation') == 38:
                    api.command('CLEAR_INPUT 0')
                    released = True
                hits = max(hits, num('mk_hits', 2))
            assert 38 in seen, (fighter, mirror, 'rush not selected', seen)
            assert hits == 1, (fighter, mirror, 'rush contact')
            assert num('mk_action') == 0 and num('mk_jump_height') == 0
            cases.append(dict(fighter=fighter, facing=int(mirror), move='rush'))
        print(f'PS1 projectile/rush passed for fighter {fighter}', flush=True)
    if only=='liu':return dict(passed=True,cases=cases,opaque_pixel_frames=pixel_frames)
    # Wrong buttons and expired input must not start a projectile. Sub-Zero's
    # D,F+HP is sky ice and Liu's F,F+LP is low fireball; use Block as their
    # invalid trigger while testing those valid moves in their own suites.
    for fighter, wrong in ((1, 1), (2, 2048), (3, 2), (5, 2048)):
        clean(fighter, False)
        keys(128 if fighter == 5 else 32)
        keys(0, 3)
        keys((64 if fighter == 1 else 128) | wrong)
        assert num('mk_action') != 11 and num('mk_projectile') == 0, (fighter,wrong,'invalid projectile trigger')
    for fighter, chord in ((1, 2|512), (2, 1|2048), (3, 1|2048), (5, 2|512),
                           (1, 2|1024), (2, 1|1024), (3, 1|1024), (5, 2|1024)):
        clean(fighter, False)
        keys(128 if fighter == 5 else 32)
        keys(0, 3)
        keys((64 if fighter == 1 else 128) | chord)
        assert num('mk_action') != 11 and num('mk_projectile') == 0, (fighter, 'illegal extra button')
    clean(2, False)
    keys(32)
    keys(0, 35)
    keys(128 | 1)
    assert num('mk_action') != 11 and num('mk_projectile') == 0
    clean(1, False)
    keys(256, 25)
    keys(0, 6)
    assert num('mk_action') != 12, 'short low-kick hold started a ball'
    # Block ice without freezing.
    clean(2, False)
    api.command('SET_INPUT 1 2048 1000')
    keys(32)
    keys(0, 3)
    keys(128 | 1)
    for _ in range(35):
        frame()
    assert int.from_bytes(read('mk_blocks', 4)[2:], 'little') == 1
    assert read('mk_action', 2)[1] != 14
    cases.append(dict(move='invalid buttons, expired command, short charge, blocked ice'))
    clean(3, False)
    keys(64, 12)  # Older, irrelevant direction must not age the latest D,F pair.
    keys(32, 12)
    keys(0, 3)
    api.command('SET_INPUT 0 129 1000')
    observed = False
    for _ in range(12):
        frame()
        observed |= num('mk_psx_animation') == 36
        if observed:
            api.command('CLEAR_INPUT 0')
    assert observed, 'older direction invalidated a valid recent command'
    cases.append(dict(move='latest two direction timestamps'))
    opposing()
    cases.append(dict(move='opposing knives pass through and trade'))
    for fighter in (1, 2, 3, 5):
        clean(fighter, False)
        write('mk_game_mode', [0])
        write('cpu_plan', [6])
        write('cpu_guard', [0])
        write('cpu_special_cooldown', [120])
        seen = False
        for _ in range(24):
            frame()
            seen |= read('mk_psx_animation', 2)[1] == 36
        assert seen, (fighter, 'CPU did not enter the source projectile command')
        cases.append(dict(fighter=fighter, move='CPU physical command plan'))
    # Cyrax: net (random bit 32 clear), teleport (bit 32 set), and the bomb plan
    # that holds LK past 0x10 ticks before forward forward + HK.
    for plan, rnd, action, kind, move in ((6, 0, 11, (0, 12), 'net'), (6, 32, 12, (0, 255), 'teleport'), (64 + 48, 0, 11, (13, 14), 'bomb')):
        clean(4, False)
        write('mk_game_mode', [0])
        write('cpu_plan', [plan])
        write('cpu_random', [rnd])
        write('cpu_guard', [0])
        write('cpu_special_cooldown', [120])
        seen = False
        for _ in range(70):
            frame()
            if read('mk_action', 2)[1] == action and kind[0] <= read('mk_strike_kind', 2)[1] <= kind[1]:
                seen = True
                break
        assert seen, ('CPU Cyrax', move, read('mk_action', 2)[1], read('mk_strike_kind', 2)[1])
        if move == 'bomb':
            assert read('mk_strike_kind', 2)[1] == 14, 'CPU Cyrax threw the mid bomb'
        cases.append(dict(fighter=4, move='CPU Cyrax ' + move))
    return dict(passed=True, cases=cases, opaque_pixel_frames=pixel_frames)
