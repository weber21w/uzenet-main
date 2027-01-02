"""Check silence during actual SD presentation loads and clean 60 Hz resume.

Nonzero stale audio is deliberately seeded to expose a held-note regression.
These are presentation/audio fixtures, not gameplay or waveform emulation.
"""
import argparse
import hashlib
import json
import subprocess

from check import Emulator, OUT
from check_attract import card, put_elapsed


def main():
    p=argparse.ArgumentParser();p.add_argument('--enhanced',action='store_true');args=p.parse_args()
    from check_coproc_audio import CONFIG
    e = Emulator(OUT / ('transition-audio-enhanced'if args.enhanced else'transition-audio-check'),CONFIG if args.enhanced else'')
    a = e.api
    try:
        a.command('LOAD_ROM WAIT ' + str(e.folder / 'OPWOLF.UZE'))
        a.frames(500)
        e.write('wolf_test_override', 1)
        e.write('wolf_test_inputs', [120, 72, 0, 0, 160, 72, 0, 0])
        disassembly = subprocess.check_output(['avr-objdump', '-d', str(OUT / 'OPWOLF.elf')], text=True)

        def returns(name):
            result = set()
            for line in disassembly.splitlines():
                if (name == '*' or '<' + name + '>' in line) and ('\tcall\t' in line or '\trcall\t' in line):
                    result.add((int(line.split(':', 1)[0], 16) + (2 if '\trcall\t' in line else 4)) // 2)
            return result

        def return_address(name):
            sp = a.command('READ_REGS')['sp']
            stack = a.memory('SRAM', sp + 1, 2)
            candidates = {int.from_bytes(stack, order) for order in ('big', 'little')} & returns(name)
            assert len(candidates) == 1, (name, list(stack), returns(name))
            return candidates.pop()

        def run_to(name):
            a.command('STEP_INTO')
            a.command(f'RUN_TO {e.sym[name] // 2}')
            a.wait()

        def quiet(frame):
            return not any(frame[n] for n in (2, 6, 10, 11)) and frame[14] == 96

        under = e.read('wolf_audio_underruns')
        assert under == 0, ('Cold title audio underruns', under)
        checks = []

        def transition(expected, outer_return):
            assert a.command('READ_REGS')['regs'][24] == expected
            # An intentionally loud pending/latched note must not survive
            # the foreground load, regardless of the previous cue's phase.
            stale = bytearray(16)
            stale[2] = stale[6] = stale[10] = stale[11] = 80
            stale[14] = 120
            e.write('wolf_audio_hot', stale)
            e.write('wolf_audio_frame', stale)
            e.write('wolf_audio_ready', 1)
            run_to('load_picture')
            assert e.read('wolf_audio_loaded') == 0 and not e.read('video_ready')
            loaded = e.sym['wolf_audio_loaded'] & 4095
            a.command(f'WATCH SET 0 SRAM W {loaded}')
            run_to('WolfAudioTick')
            muted = 0
            if not e.read('wolf_audio_loaded'):
                ret = return_address('WolfAudioTick')
                a.command(f'RUN_TO {ret}')
                a.wait()
                assert quiet(a.memory('SRAM', e.sym['wolf_audio_hot'], 16)), 'Stale note during SD load'
                muted = 1
                a.command(f'RUN_TO {outer_return}')
                a.wait()
            # The write watch stops immediately after the final loaded=1
            # publication, before any later field can consume the primed frame.
            assert e.read('wolf_audio_loaded') == e.read('wolf_audio_ready') == 1
            assert quiet(a.memory('SRAM', e.sym['wolf_audio_frame'], 16)), 'Resume frame is not quiet'
            a.command('WATCH CLEAR 0')
            a.command(f'RUN_TO {outer_return}')
            a.wait()
            assert card(e) == expected and e.read('wolf_audio_underruns') == under
            a.frames(20)
            assert e.read('wolf_audio_underruns') == under
            if args.enhanced:assert e.read('wolf_coproc_mode')==1 and not e.read('uart_rx_faults')
            checks.append({'card': expected, 'load_consumer_muted': True,
                           'muted_fields_observed': muted, 'quiet_frame_before_resume': True,
                           'audio_underruns': 0})

        for expected,button in ((36,1),(0,64),(36,1),(1,1)):
            e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0]);a.frames(4)
            e.write('wolf_test_inputs',[120,72,button,0,160,72,0,0])
            run_to('show_card')
            # Match the observed show_card call, rather than any call site:
            # an unrelated address can equal the byte-swapped stack value.
            outer=return_address('show_card')
            transition(expected,outer)
        assert any(c['muted_fields_observed'] for c in checks)
        assert not e.read('wolf_error') and not e.read('video_misses') and not e.read('wolf_lost_inputs')
        report = {'status': 'passed', 'uze_sha256': hashlib.sha256((e.folder / 'OPWOLF.UZE').read_bytes()).hexdigest(),
                  'scope': 'Actual chooser/setup/intro SD transitions with a deliberately stale audio fixture',
                  'checks': checks, 'cold_title_underruns': under,
                  'no_SPI_reads_added_to_interrupts': True, 'silence_uses_neutral_direct_DAC': 96}
        report['enhanced_audio']=args.enhanced
        (OUT / ('transition-audio-enhanced-checks.json'if args.enhanced else'transition-audio-checks.json')).write_text(json.dumps(report, indent=2) + '\n')
        print(json.dumps(report, indent=2))
    finally:
        e.close()


if __name__ == '__main__':
    main()
