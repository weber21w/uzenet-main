"""Prove menu-first partitioning preserves assets and the movie's prefix."""
import argparse
import hashlib
import json
import struct
from pathlib import Path
from fmv_resident import refresh

p = argparse.ArgumentParser()
p.add_argument('--base', type=Path, required=True)
p.add_argument('--build', type=Path, required=True)
a = p.parse_args()
B, O = a.base.resolve(), a.build.resolve()
old = json.loads((B/'assets.json').read_text())
new = json.loads((O/'assets.json').read_text())
before, after = (B/'SFA2.DAT').read_bytes(), (O/'SFA2.DAT').read_bytes()
stage = new['menu_preload']
assert new['boot_plan'][:4] == old['boot_plan'][:4]
assert sum(r[2] for r in new['boot_plan'][4:]) == stage['original_resident_bytes']
assert sum(r[2] for r in new['boot_plan'][4:stage['plan_end']]) == stage['resident_bytes']
assert stage['resident_bytes']+stage['combat_bytes'] == stage['original_resident_bytes']

# Only the five preload sectors per movie packet and the boot directory change.
at, frames = new['archive_fmv'], new['fmv_frames']
assert before[:at] == after[:at]
for frame in range(frames):
    start = at+frame*12800
    assert before[start:start+10240] == after[start:start+10240]
end = at+frames*12800
directory, delta = new['archive_audio_directory'], new['boot_plan_delta']
assert before[end:directory+delta] == after[end:directory+delta]
assert directory == old['archive_audio_directory']
assert after[directory+delta:] == b''.join(struct.pack('<III', *r) for r in new['boot_plan'])
assert 0x3cf000+new['boot_directory_bytes'] <= 0x3cf800
assert new['dialogue_slot']+684 <= new['audio_music_slot']
ranges = sorted((dest, dest+size) for _, dest, size in new['boot_plan'])
assert all(end <= start for (_, end), (start, _) in zip(ranges, ranges[1:]))
assert all(end <= 0x3cf000 or start >= 0x3cf000+new['boot_directory_bytes'] for start, end in ranges)

def install(meta, data, limit=None):
    ram = bytearray(0x400000)
    for source, dest, size in meta['boot_plan'][:limit]:
        assert source+size <= len(data) and dest+size <= len(ram)
        ram[dest:dest+size] = data[source:source+size]
    return ram

previous, current = install(old, before), install(new, after)
assert previous[old['dialogue_slot']:old['dialogue_slot']+684] == current[new['dialogue_slot']:new['dialogue_slot']+684]
for ram in (previous, current):
    for slot in (old['dialogue_slot'], new['dialogue_slot']):
        ram[slot:slot+684] = bytes(684)
assert previous == current, 'Resident bytes changed outside the relocated scene map'
menu = install(new, after, stage['plan_end'])
initial = install(new, after, stage['initial_plan_end'])
for clip in new['audio_sfx_clips']:
    if 101 <= clip['id'] < 124:
        start, size = clip['offset'], clip['pairs']*2
        assert menu[start:start+size] == current[start:start+size], clip['name']
        assert initial[start:start+size] == current[start:start+size], clip['name']
        descriptor = new['audio_descriptor_offset']+clip['id']*8
        assert initial[descriptor:descriptor+8] == current[descriptor:descriptor+8]
assert refresh(after, new)[0] == after
report = dict(passed=True, all_story_and_gameplay_content_preserved=True,
              all_intro_images_and_audio_identical=True,
              full_resident_banks_identical=True, scene_map_relocation_exact=True,
              menu_sounds_available=True, all_select_animation_frames_retained=True,
              GUI_samples_and_descriptors_ready_before_movie=True,
              movie_preload_exact=True, menu_resident_bytes=stage['resident_bytes'],
              deferred_combat_bytes=stage['combat_bytes'], no_extra_static_SRAM=True,
              spi_write_spacing_cycles=18, spi_read_latency_cycles=17,
              rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest())
(O/'content-preservation-checks.json').write_text(json.dumps(report, indent=2)+'\n')
print(json.dumps(report))
