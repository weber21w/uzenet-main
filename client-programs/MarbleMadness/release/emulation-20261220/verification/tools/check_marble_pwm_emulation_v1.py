"""Capture current-ROM AVR PWM through intro, live play, pause/resume and exit.

Actual controller/UI path only; no audio registers or game state are injected.
Digital PWM checks do not establish analog output quality on physical hardware.
"""
import hashlib
import json
import os
import struct
import wave
from pathlib import Path

from marble_test_console_v1 import Console
from marble_audio_reference_v2 import pitch_data

ROOT = Path(__file__).resolve().parents[1]
PROJECT = ROOT / os.environ.get('MM_ONLINE_PROJECT', 'build/marble-dual140-v1-candidate5/rebuild/MarbleMadness')
OUT = ROOT / os.environ.get('MM_PWM_OUT', 'build/marble-pwm-emulation-v1')


def main():
    assert not OUT.exists()
    OUT.mkdir(parents=True)
    game = json.loads((ROOT / os.environ.get('MM_ONLINE_GAME', 'build/marble-dual140-v1-candidate5/results.json')).read_text())
    c, error, seq, events, checks = None, None, 0, [], []
    def drain():
        nonlocal seq
        assert seq >= c.cmd('AUDIO_DEBUG STATUS')['first_seq'], 'PWM trace overrun'
        while True:
            r = c.cmd(f'AUDIO_DEBUG READ {seq} 256')
            events.extend(r['events'])
            seq = r['next_seq']
            if not r['count']:
                break
    def fields(n):
        while n:
            count = min(n, 8)
            c.frames(count)
            drain()
            n -= count
    def paused():
        return c.memory(c.sym['game'] + 28, 1)[0]
    def toggle(seat):
        c.cmd(f'SET_INPUT {seat} 8 100000')
        fields(3)
        c.cmd(f'SET_INPUT {seat} 0 100000')
        fields(3)
        c.run('mm_direct_field_begin')
        drain()
    try:
        c = Console(OUT, game)
        c.run('mm_manager_begin')
        c.cmd('SET_INPUT 0 0 100000')
        c.run('mm_direct_menu_wait')
        c.cmd('SET_INPUT 0 8 100000')
        c.run('mm_manager_ready')
        c.sym['request'] = 0xf030
        c.run('request')
        from marble_test_console_v1 import symbols
        c.sym = symbols(PROJECT, 'course-0')
        c.cmd('SET_INPUT 0 0 100000')
        c.run('main')
        c.run('MmAudioStart')
        c.cmd('AUDIO_DEBUG ENABLE')
        seq = c.cmd('AUDIO_DEBUG CLEAR')['first_seq']
        fields(104)
        assert c.number('tag') == 64 and not c.number('direct_frame', 2)
        checks.append('get-ready intro before physics')
        c.run('mm_direct_boot_end')
        drain()
        assert c.number('tag') == 8 and c.read('SPIRAM', 0, 8192) == pitch_data()
        c.run('mm_direct_field_begin')
        for _ in range(30):
            fields(8)
            c.run('mm_direct_field_begin')
            drain()
            assert not any(c.number(n, 2 if n == 'direct_missed' else 1)
                for n in ('direct_missed', 'direct_overflow', 'driver_fault'))
        checks.append('live course music with active scanout')
        for seat in (0, 1):
            toggle(seat)
            assert paused()
            clock = c.number('clock_byte')
            first = len(events)
            fields(12)
            c.run('mm_direct_field_begin')
            drain()
            assert c.number('clock_byte') == clock
            assert all(not c.number(n) for n in ('ApuPulse1Amp', 'ApuPulse2Amp', 'ApuTriAmp', 'ApuNoiseAmp'))
            assert events[first:] and all(e['value'] == 128 for e in events[first:])
            toggle(seat)
            assert not paused() and c.number('clock_byte') != clock
            checks.append(f'controller {seat + 1} pause freezes sequencer and outputs midpoint; resume advances')
        fields(48)
        c.run('mm_direct_field_begin')
        drain()
        c.cmd('AUDIO_DEBUG DISABLE')
        assert len({e['value'] for e in events}) > 20
        assert all(0 < e['value'] < 255 for e in events)
        assert all(a['cycle'] < b['cycle'] and b['cycle'] - a['cycle'] <= 2200
                   for a, b in zip(events, events[1:])), 'PWM timestamp discontinuity'
        c.cmd('SET_INPUT 0 12 100000')
        c.run('MmStorageReturnManager')
        assert all(not c.number(n) for n in ('ApuPulse1Amp', 'ApuPulse2Amp', 'ApuTriAmp', 'ApuNoiseAmp'))
        checks.append('menu exit mutes all voices before SD programming')
        first, last = events[0]['cycle'], events[-1]['cycle']
        samples, at = bytearray(), 0
        for n in range(int((last - first) * 15734 / 28636360)):
            cycle = first + n * 28636360 / 15734
            while at + 1 < len(events) and events[at + 1]['cycle'] <= cycle:
                at += 1
            samples.append(events[at]['value'])
        with wave.open(str(OUT / 'marble-emulator-audio.wav'), 'wb') as wav:
            wav.setnchannels(1)
            wav.setsampwidth(1)
            wav.setframerate(15734)
            wav.writeframes(samples)
        (OUT / 'pwm-events.bin').write_bytes(b''.join(struct.pack('<QB', e['cycle'], e['value']) for e in events))
        assert sorted(p.name for p in c.card.iterdir()) == ['MarbleMadness.uze']
        print('PASS current-ROM PWM', len(events), 'events;', checks, flush=True)
    except BaseException as e:
        error = repr(e)
        raise
    finally:
        report = dict(passed=error is None, error=error, scope=__doc__,
            rom_sha256=game['sha256'], emulator_sha256=c.emulator_sha256 if c else None,
            state_injected=False, audio_injected=False, actual_controller_input=True,
            physical_audio_tested=False, single_uze=True, pwm_events=len(events), checks=checks,
            artifacts={p.name: hashlib.sha256(p.read_bytes()).hexdigest()
                       for p in OUT.iterdir() if p.suffix in ('.wav', '.bin')})
        (OUT / 'results.json').write_text(json.dumps(report, indent=2) + '\n')
        if c:
            c.close()


if __name__ == '__main__':
    main()
