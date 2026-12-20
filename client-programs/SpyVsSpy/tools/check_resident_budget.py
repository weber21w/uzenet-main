#!/usr/bin/env python3
"""Link implemented gameplay roots into the resident renderer/loader for sizing.

The action I/O and work-clock drivers are unfinished. This audit requires
explicit test-only adapters; its ELF must not be deployed. This is no full-game fit or timing proof.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import shlex
import subprocess
from rom import ROOT, Rom, source_rom, write_if_changed

ROOTS = ('spy_player_inputs_9af8', 'spy_motion_8950', 'spy_movement_stage_9b0c',
         'spy_transition_stage_9b19', 'spy_mechanism_stage_9b25', 'spy_object_stage_9b32',
         'spy_animation_89b9', 'spy_combat_both_a606', 'spy_inhibit_both_f9de',
         'spy_poison_both_ed6d', 'spy_reject_daac', 'spy_source_project_9bb4',
         'spy_source_sprites_9b55', 'spy_items_cleanup_8594', 'spy_status_held_both_c914',
         'spy_status_exit_both_fa76', 'spy_status_overlay_both_ef23', 'spy_clock_8341',
         'spy_music_idle_9bfa', 'spy_death_both_e119', 'spy_actions_both_a333',
         'spy_gameplay_stage_9b39','spy_ai_both_f212','spy_gameplay_control_9a9a','spy_gameplay_loop_9a43','spy_audio_tick_cd06','spy_apu_reset','spy_apu_write','spy_apu_status','spy_apu_advance',
         'spy_apu_bus_reset','spy_apu_bus_sync','spy_apu_bus_read','spy_apu_bus_write')


def main(args):
    assert args.test_action_io and args.test_work_instructions, 'Production action I/O and work-clock bindings are not implemented'
    directory = ROOT / 'data/tests/resident-budget'; directory.mkdir(parents=True, exist_ok=True)
    work = ROOT / 'default'; elf = directory / 'implemented.elf'; fixture = directory / 'action_io_fixture.o'
    lines = Path(args.link_log).read_text().splitlines()
    links = [shlex.split(line) for line in lines if line.startswith(args.avr_prefix+'gcc -mmcu=')
             and '-o SpyVsSpy.elf' in line]
    assert len(links) == 1, 'Supply a log containing exactly one normal resident link'
    argv = links[0]
    argv = [s.replace('-Map=SpyVsSpy.map', '-Map='+str(directory/'implemented.map')) for s in argv]
    argv[argv.index('-o')+1] = str(elf)
    compile_argv = [args.avr_prefix+'gcc', '-mmcu=atmega644', '-Os', '-g', '-x', 'assembler-with-cpp',
                    '-c', str(ROOT/'tests/action_io_fixture.S'), '-o', str(fixture)]
    subprocess.run(compile_argv, check=True, cwd=work)
    # Reproduce the exact test observer without its included main/I/O fixture.
    work_source = directory/'work_instruction_fixture.S'
    source = (ROOT/'tests/time_expiry_fixture.S').read_text()
    assert source.startswith('#include "action_call_fixture.S"\n')
    write_if_changed(work_source,source.partition('\n')[2])
    work_object = directory/'work_instruction_fixture.o'
    work_compile = [args.avr_prefix+'gcc','-mmcu=atmega644','-Os','-g','-x','assembler-with-cpp',
                    '-c',str(work_source),'-o',str(work_object)]
    subprocess.run(work_compile,check=True,cwd=work)
    argv += [str(fixture),str(work_object), '-Wl,'+','.join('--undefined='+root for root in ROOTS)]
    objects = [s for s in argv if s.endswith('.o')]
    def defined(paths):
        return {p[-1] for line in subprocess.check_output([args.avr_prefix+'nm', '--defined-only', *paths],
                cwd=work, text=True).splitlines() if len(p := line.split()) >= 3}
    assert set(ROOTS) <= defined(objects)
    subprocess.run(argv, check=True, cwd=work)
    assert set(ROOTS) <= defined([str(elf)])
    size = subprocess.check_output([args.avr_prefix+'size', '-A', str(elf)], text=True)
    sections = {p[0]: int(p[1]) for line in size.splitlines() if len(p := line.split()) == 3 and p[0].startswith('.')}
    program = sections.get('.text', 0) + sections.get('.data', 0)
    assert program <= 61440, program
    # Reuse the normal smoke source inventory, adding the explicitly audited modules.
    smoke = json.loads((ROOT/'data/tests/stream-runtime/title-report.json').read_text())
    paths = set(smoke['sources']) | {str(p.relative_to(ROOT)) for p in (ROOT/'src').glob('*.S')}
    paths |= {'src/apu_model.h','src/apu_bus.h','tools/check_resident_budget.py', 'tests/action_io_fixture.S','tests/time_expiry_fixture.S',
              str(work_source.relative_to(ROOT))}
    hashes = {p: sha256((ROOT/p).read_bytes()).hexdigest() for p in sorted(paths)}
    object_hashes = {p: sha256((work/p).read_bytes()).hexdigest() for p in objects}
    report = {'passed': True, 'scope': __doc__, 'rom_sha256': Rom.read(source_rom()).digest,
        'roots': ROOTS, 'resident_program_bytes': program, 'resident_app_limit_bytes': 61440,
        'remaining_bytes_before_missing_code': 61440-program, 'sources': hashes, 'objects': object_hashes,
        'test_only_action_io_binding': True,'test_only_work_instruction_binding': True,
        'work_binding_scope': 'F11D-only observer resolves the shared work symbol for link sizing; it does not run ending EA82 or production NMI/audio. Diagnostic ELF is not deployable.',
        'test_binding_compile_argv': [compile_argv,work_compile],
        'link_argv': argv, 'link_working_directory': 'default', 'elf_sha256': sha256(elf.read_bytes()).hexdigest(),
        'missing_scope': ['production main-loop/source-time integration',
            'production action I/O binding, production source-work binding, full NMI/work/audio scheduling and synthesis',
            'incremental rendering/integration changes', 'Uzenet transport and rollback']}
    write_if_changed(directory/'report.json', json.dumps(report, indent=2)+'\n')
    print(f'PASS: diagnostic resident audit {program}/61440 bytes, {61440-program} before missing code')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--link-log', required=True)
    p.add_argument('--test-action-io', action='store_true')
    p.add_argument('--test-work-instructions', action='store_true')
    p.add_argument('--avr-prefix', default='avr-')
    main(p.parse_args())
