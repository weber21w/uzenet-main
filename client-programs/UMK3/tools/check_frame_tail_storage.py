"""Audit prospective voice storage without changing the running program.

Canaries are planted at main, before the real SPI/SD initialization. Existing
boot/selection and every-arena physical pause fixtures exercise the program.
Only unused tails of framebuffer banks61/62 are changed by the debugger.
"""
import hashlib,json
from native_fixture import Scene
from native_picture import asset_dir
from check_pause_pixels import exercise as pause_pixels

REGIONS = [(bank * 65536 + 10240, 65536 - 10240) for bank in (61, 62)]


def pattern(address, size):
    return bytes(((n * 37) ^ (n >> 8) ^ (address >> 16) * 11) & 255 for n in range(size))


def seed(api):
    for address, size in REGIONS:
        data = pattern(address, size)
        commands = [f'WRITE_MEM SPIRAM {address + n} ' + ' '.join(map(str, data[n:n + 256]))
                    for n in range(0, size, 256)]
        for n in range(0, len(commands), 8):
            api.commands(commands[n:n + 8])


def exercise(api, symbols, reset, voice_payload=False):
    scene = Scene(api, symbols)
    cases = []
    if voice_payload:
        out=asset_dir();metadata=json.loads((out/'audio.json').read_text());blob=(out/'AUDIO.DAT').read_bytes()
        wanted_regions=[(r['address'],blob[r['disk_offset']:r['disk_offset']+r['bytes']]) for r in metadata['far_voice_regions']]
        assert len(wanted_regions)==2 and sum(len(data) for _,data in wanted_regions)==58924
        from check_freeze_pause import exercise as freeze_pause
        assert freeze_pause(api,symbols,reset)['passed']
        reset(1)
        keys=scene.raw('mk_ice_keys',8);cache=api.memory('SPIRAM',0x3f8000,16384)
        assert any(keys),'Native clone did not warm the frozen-pixel cache'
    else:wanted_regions=[(address,pattern(address,size)) for address,size in REGIONS]

    def verify(label):
        for address, wanted in wanted_regions:
            actual = api.memory('SPIRAM', address, len(wanted))
            if actual != wanted:
                first = next(n for n, (a, b) in enumerate(zip(actual, wanted)) if a != b)
                raise AssertionError((label, 'frame tail overwritten', hex(address + first), actual[first], wanted[first]))
        if voice_payload:
            assert scene.raw('mk_ice_keys',8)==keys,(label,'Warm frozen cache keys changed')
            assert api.memory('SPIRAM',0x3f8000,16384)==cache,(label,'Warm frozen pixel bytes changed')
        cases.append(dict(test=label, checked_bytes=sum(len(data) for _, data in wanted_regions)))

    def run(label):
        api.command('STEP_INTO')
        api.command(f'RUN_TO {symbols[label] // 2}')
        api.wait()

    def guarded_reset(fighter, mirror=False):
        verify('before combat reset / previous arena resume')
        reset(fighter, mirror)
        verify('after combat reset')

    verify('cold boot, title, selection, versus and fight')
    paused = pause_pixels(api, symbols, guarded_reset)
    assert paused['passed'] and paused['stages'] == 11 and len(paused['cases']) == 33
    verify('after eleven arena loads, thirty-three pause choices and resumes')

    # Return through the actual pause-to-title loader, then enter selection.
    # The previous resume stopped before the next pad latch. Let its Start
    # release reach both the ISR and foreground before pressing it again.
    api.frames(4)
    assert not (int.from_bytes(scene.raw('previous',2),'little')&8), 'Prior resume Start has not been released'
    api.command('SET_INPUT 0 8 120')
    run('mk_pause_ready')
    api.command('CLEAR_INPUT 0')
    api.frames(3)
    for _ in range(2):
        api.command('SET_INPUT 0 32 120')
        api.frames(8)
        api.command('CLEAR_INPUT 0')
        api.frames(4)
    assert scene.raw('mk_pause_choice', 1) == b'\2'
    api.command('SET_INPUT 0 256 120')
    run('mk_title_ready')
    api.command('CLEAR_INPUT 0')
    api.frames(4)
    verify('physical pause-to-title return and warm frontend load')
    api.command('SET_INPUT 0 8 120')
    run('mk_front_ready')
    api.command('CLEAR_INPUT 0')
    api.frames(4)
    verify('physical title-to-selection return')
    return dict(passed=True, cases=cases, stages=11, pause_choices=33,
                regions=[dict(address=a, bytes=len(data), sha256=hashlib.sha256(data).hexdigest()) for a, data in wanted_regions],
                preserved_bytes=sum(len(data) for _, data in wanted_regions), voices_implemented=voice_payload,
                warm_frozen_cache_checked=voice_payload,
                scope=('Actual loaded voice bytes and naturally warmed frozen-pixel cache survive all11 arena loads,33 physical pause choices/resumes and warm title/selection return. Cold source-to-SPI equality and full ISR decoding have separate checks.' if voice_payload else 'Prospective storage audit on the unchanged fitted ROM: exact randomized tail bytes survive cold boot, title/select/versus, all11 arena loads and33 physical pause choices/resumes, and warm title/selection return. Actual voice export/loading/playback still require separate validation.'))
