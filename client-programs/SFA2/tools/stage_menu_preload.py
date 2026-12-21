"""Load menu dependencies first; continue the same resident prefix before VS.

No asset is removed or transcoded. Movie preload sectors follow this same
ordering, so skipping at any packet boundary leaves a resumable prefix.
"""
import argparse
import hashlib
import json
import re
import shutil
import struct
from pathlib import Path
from fmv_resident import refresh


def generate(out, meta):
    assert 'menu_preload' not in meta
    original = (out/'WALK.DAT').read_bytes()
    old_plan = [list(p) for p in meta['boot_plan']]
    # Menus emit GUI sounds from the announcer bank, not fighter voices.
    # They still need the common descriptor/voice directory and the selected
    # fighter registry, but none of the combat tables or fighter samples.
    registry_start = meta['fighter_registry_offset']
    registry_end = registry_start + len(meta['fighter_registry'])*22
    shared = next(p for p in old_plan[4:]
                  if p[1] <= registry_start < registry_end <= p[1]+p[2])
    source, dest, size = shared
    cuts = [dest, registry_start, registry_end, dest+size]
    pieces = [[source+a-dest, a, b-a] for a, b in zip(cuts, cuts[1:])]
    high = next(p for p in old_plan[4:] if p[1] == meta['audio_descriptor_offset'])
    samples = min(c['offset'] for c in meta['audio_sfx_clips'] if c.get('resident_extension') and c['offset']>=high[1])
    header_size = samples-high[1]
    assert header_size == len(meta['audio_sfx_clips'])*8+sum(map(len, meta['audio_voice_ids']))
    menu = [old_plan[4], [high[0], high[1], header_size]] + old_plan[5:7] + [pieces[1]]
    combat = [pieces[0], pieces[2]]
    for p in old_plan[7:]:
        if p == high:
            combat.append([p[0]+header_size, samples, p[2]-header_size])
        elif p != shared:
            combat.append(p)
    plan = old_plan[:4] + menu + combat
    menu_end = 4+len(menu)
    menu_bytes = sum(p[2] for p in menu)
    total = sum(p[2] for p in plan[4:])
    assert total == sum(p[2] for p in old_plan[4:])

    # Extra plan records no longer leave room for the scene map beside the
    # permanent directory. Place the map after the low scene directory.
    scene = meta['scene_storage']
    map_slot = (scene['directory_slot']+scene['directory_bytes']+3) & ~3
    assert map_slot+684 <= meta['audio_music_slot']
    for p in plan:
        if p[1] == meta['dialogue_slot']:
            assert p[2] == 684
            p[1] = map_slot
    directory = meta['archive_audio_directory']
    delta = meta['boot_plan_delta']
    assert directory+meta['boot_directory_bytes'] == len(original)
    prefix = original[directory:directory+delta]
    data = original[:directory] + prefix + b''.join(struct.pack('<III', *p) for p in plan)
    directory_bytes = delta+len(plan)*12
    assert 0x3cf000+directory_bytes <= 0x3cf800
    meta.update(boot_plan=plan, boot_directory_bytes=directory_bytes,
                archive_bytes=len(data), dialogue_slot=map_slot,
                menu_preload=dict(plan_end=menu_end, initial_plan_end=6, resident_bytes=menu_bytes,
                                  combat_bytes=total-menu_bytes,
                                  original_resident_bytes=total,
                                  audio_directory_range=[high[1], samples],
                                  registry_range=[registry_start, registry_end]))

    def defines(file, values):
        text = (out/file).read_text()
        for key, value in values.items():
            text, n = re.subn(r'(?m)^#define '+key+r' .*$', f'#define {key} {value}', text)
            assert n == 1, key
        (out/file).write_text(text)

    defines('archive_assets.h', dict(ARCHIVE_BYTES=f'{len(data)}UL',
        AUDIO_DIRECTORY_BYTES=directory_bytes, BOOT_PLAN_COUNT=len(plan),
        BOOT_BYTES=f'{sum(p[2] for p in plan)+directory_bytes}UL'))
    defines('dialogue_assets.h', dict(DIALOGUE_SLOT=f'{map_slot}UL',
                                    MENU_RANGE_SLOT=f'{map_slot+722}UL'))
    with (out/'fmv_assets.h').open('a') as f:
        f.write(f'#define BOOT_MENU_PLAN_END {menu_end}\n'
                f'#define BOOT_MENU_INITIAL_PLAN_END 6\n'
                f'#define BOOT_MENU_RESIDENT_BYTES {menu_bytes}UL\n')
    data, report = refresh(data, meta)
    # Never overwrite the checkpoint linked by the relink workflow.
    (out/'WALK.DAT').unlink()
    (out/'WALK.DAT').write_bytes(data)
    (out/'assets.json').write_text(json.dumps(meta, indent=2)+'\n')
    (out/'fmv-resident-checks.json').write_text(json.dumps(report, indent=2)+'\n')
    return meta


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('--base', type=Path, required=True)
    p.add_argument('--out', type=Path, required=True)
    a = p.parse_args()
    base, out = a.base.resolve(), a.out.resolve()
    assert base != out
    out.mkdir(exist_ok=True, parents=True)
    for source in base.iterdir():
        if source.is_file() and (source.suffix in ('.h', '.inc') or
                                source.name in ('assets.json', 'roster-assets.json')):
            shutil.copyfile(source, out/source.name)
    for name in ('WALK.DAT', 'SFA2.DAT'):
        (out/name).unlink(missing_ok=True)
    (out/'WALK.DAT').symlink_to((base/'SFA2.DAT').resolve())
    meta = generate(out, json.loads((out/'assets.json').read_text()))
    (out/'SFA2.DAT').symlink_to('WALK.DAT')
    print(json.dumps(meta['menu_preload']))
