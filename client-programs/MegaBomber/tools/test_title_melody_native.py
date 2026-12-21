#!/usr/bin/env python3
"""Verify every packed title note reaches the real AVR note starter."""
import collections
import json

from capture_midi_soundbank import Capture, ROOT
from music_format import events

OUT = ROOT / 'build/midi-title-melody/native-note-trace'
OUT.mkdir(parents=True, exist_ok=True)

with Capture(OUT, 'title-notes') as cap:
    cap.song('TITLE')
    at, length = cap.bounds['TITLE']
    programs = [0] * 5
    checked = 0
    attacks = collections.Counter()
    resumed = 0
    remembered = None
    for event in events(cap.bank[at:at + length]):
        payload = event.payload
        channel = payload[0] & 15
        if payload[0] & 240 == 192:
            programs[channel] = payload[1]
        elif payload[0] & 240 == 144:
            expected = [channel, programs[channel], payload[1], payload[2] * 2]
            while True:
                state = cap.emu.stop(cap.sy, 'TriggerNote')
                regs = state['regs']
                observed = [regs[i] for i in (24, 22, 20, 18)]
                if observed == expected:
                    break
                # The existing engine also calls TriggerNote when a channel-5
                # patch ends while a nonzero music note is remembered. These
                # are separate from score events and must not hide a skip.
                track = cap.read('tracks', 80)[64:80]
                assert observed == remembered and observed[3], (event.frame, observed, expected, checked)
                assert not track[cap.fields['patchPlaying']] and not track[cap.fields['priority']]
                resumed += 1
                assert resumed < 10
                cap.emu.cmd('STEP_INTO')
                cap.emu.wait()
            checked += 1
            if payload[2]:
                attacks['noise' if channel == 3 else str(programs[channel])] += 1
                if channel == 3:
                    programs[channel] = payload[1] # Noise notes select and remember their patch.
            if channel == 4:
                remembered = expected
            # Advance past the current breakpoint before awaiting the next call.
            cap.emu.cmd('STEP_INTO')
            cap.emu.wait()
    cap.emu.frames(100)
    assert cap.read('playSong') == b'\0'
    report = {'passed': True, 'rom_sha256': cap.rom_sha, 'native_note_calls_checked': checked,
              'native_attacks_by_program': dict(attacks), 'all_note_offs_checked': True,
              'existing_channel5_resume_calls_checked_separately': resumed,
              'real_SPI_RAM_player': True, 'song_terminates': True,
              'fixture': 'Debugger observes the existing AVR TriggerNote arguments; program flash and music data are unchanged.'}
    (OUT / 'verification.json').write_text(json.dumps(report, indent=2) + '\n')
    print('PASS', report, flush=True)
