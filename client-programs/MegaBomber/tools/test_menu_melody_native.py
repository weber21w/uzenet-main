#!/usr/bin/env python3
"""Observe every restored menu note through the AVR SPI RAM player and loop."""
import collections
import json
from capture_midi_soundbank import Capture, ROOT
from music_format import events

OUT = ROOT / 'build/midi-menu-melody/native-note-trace'
OUT.mkdir(parents=True, exist_ok=True)

with Capture(OUT, 'menu-notes') as cap:
    cap.arena()
    cap.song('SETUP')
    at, size = cap.bounds['SETUP']
    score = list(events(cap.bank[at:at + size]))
    programs = [0] * 5
    attacks = collections.Counter()
    checked = resumed = 0
    remembered = None
    # Check one complete pass and the five reset note-offs at its next loop.
    resets = []
    for event in score:
        if event.frame == 0 and event.payload[0] & 240 == 144:
            resets.append(event)
    for event in score + resets:
        payload = event.payload
        channel = payload[0] & 15
        if payload[0] & 240 == 192:
            programs[channel] = payload[1]
        elif payload[0] & 240 == 144:
            expected = [channel, programs[channel], payload[1], payload[2] * 2]
            while True:
                state = cap.emu.stop(cap.sy, 'TriggerNote')
                observed = [state['regs'][i] for i in (24, 22, 20, 18)]
                if observed == expected:
                    break
                track = cap.read('tracks', 80)[64:80]
                assert observed == remembered and observed[3], (event.frame, observed, expected, checked)
                assert not track[cap.fields['patchPlaying']] and not track[cap.fields['priority']]
                resumed += 1
                assert resumed < 40
                cap.emu.cmd('STEP_INTO')
                cap.emu.wait()
            checked += 1
            if payload[2]:
                attacks['noise' if channel == 3 else str(programs[channel])] += 1
                if channel == 3:
                    programs[channel] = payload[1]
            if channel == 4:
                remembered = expected
            cap.emu.cmd('STEP_INTO')
            cap.emu.wait()
    assert cap.read('playSong') == b'\1'
    report = {'passed': True, 'rom_sha256': cap.rom_sha, 'native_note_calls_checked': checked,
              'native_attacks_by_program': dict(attacks), 'all_note_offs_checked': True,
              'channel5_resume_calls_checked_separately': resumed,
              'real_SPI_RAM_player': True, 'next_loop_resets_checked': len(resets),
              'fixture': 'Observe existing AVR TriggerNote arguments; program flash and SPI music data remain unchanged.'}
    (OUT / 'verification.json').write_text(json.dumps(report, indent=2) + '\n')
    print('PASS', report, flush=True)
