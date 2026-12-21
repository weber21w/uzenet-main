"""Check that two builds load the same game data, however their archives are laid out.

Usage: check_samsho4_archive_equivalence.py <reference build> <new build>

For every matchup, both copy plans are played into a simulated SPI RAM. Then:
* every sound request (the match sound descriptors, system effects and cues
  included) must name the same clip bytes, at whatever address;
* both fighters' sprite banks, row tables, combat data and pose descriptors
  and the shared metadata must hold the same bytes at each build's own
  addresses;
and, outside the matchups, every boot copy, every story scene and its stage,
and every ending page must hold the same bytes.

Writes archive-equivalence-checks.json into the new build.
"""
import argparse, json, re, struct, sys
from pathlib import Path

SOUND_SLOT = 0x396000
DIRECTORY_SPI = 0x3cf000
PAGE = 25600


class Build:
    def __init__(self, directory):
        self.directory = directory
        self.data = (directory/'WALK.DAT').read_bytes()
        self.meta = json.loads((directory/'assets.json').read_text())
        self.header = ''.join((directory/name).read_text() for name in
                              ('samsho4_frontend.h', 'samsho4_combat_offset.h', 'frames.inc'))
        sound = json.loads((directory/'sound-reference.json').read_text())
        self.descriptor_bytes = sound['count']*8+2048
        self.fighters = len(sound['fighters'])

    def define(self, name):
        return int(re.search(r'#define '+name+r' \{?(\d+)', self.header)[1])

    def table(self, name):
        found = re.search(r'#define '+name+r' \{([^}]*)\}', self.header)
        return list(map(int, found[1].split(','))) if found else None

    def directory_at(self, spi):
        """Archive offset of the boot directory byte loaded at SPI address spi."""
        return self.meta['archive_audio_directory']+spi-DIRECTORY_SPI

    def plan(self, a, b):
        source, count = struct.unpack_from('<II', self.data, self.directory_at(self.define('SS4_SOUND_DIRECTORY'))+(a*self.fighters+b)*8)
        delta = struct.unpack_from('<I', self.data, source)[0]
        return delta, [struct.unpack_from('<III', self.data, source+4+n*12) for n in range(count)]

    def memory(self, copies):
        memory = bytearray(0x400000)
        for start, destination, size in copies:
            memory[destination:destination+size] = self.data[start:start+size]
        return memory

    def regions(self, a, b, delta):
        """(name, SPI address, bytes) of the non-sound data of a matchup."""
        n = self.fighters;result = []
        bounds, combat, descriptors = (self.define(k) for k in ('SS4_BOUNDS_STRIDE', 'SS4_COMBAT_STRIDE', 'SS4_DESCRIPTOR_BYTES'))
        for slot in range(2):
            result.append((f'art{slot}', self.meta['sprite_offset']+slot*delta))
            result.append((f'bounds{slot}', self.meta['row_bounds_offset']+slot*bounds))
            result.append((f'combat{slot}', self.define('SS4_COMBAT_OFFSET')+slot*combat))
            result.append((f'descriptors{slot}', self.define('FRAME_TABLE_OFFSET')+slot*descriptors))
        result.append(('metadata', self.define('SS4_METADATA_OFFSET')))
        return result

    def ending_pages(self):
        """Archive offset of each logical ending page."""
        first, counts = self.table('SS4_ENDING_PAGES'), self.table('SS4_ENDING_COUNTS')
        physical = self.table('SS4_ENDING_MAP') or list(range(first[-1]+counts[-1]))
        return [self.define('SS4_STORY_OFFSET')+page*PAGE for page in physical]

    def scenes(self):
        at = self.directory_at(self.define('SS4_SCENE_DIRECTORY'))
        end = self.directory_at(self.define('SS4_SOUND_DIRECTORY'))
        return [struct.unpack_from('<II', self.data, offset) for offset in range(at, end, 8)]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('reference', type=Path);p.add_argument('new', type=Path)
    a = p.parse_args()
    old, new = Build(a.reference.resolve()), Build(a.new.resolve())
    failures = [];requests = 0
    n = old.fighters
    for x in range(n):
        for y in range(n):
            plans = [build.plan(x, y) for build in (old, new)]
            memories = [build.memory(copies) for build, (_, copies) in zip((old, new), plans)]
            # Every sound request resolves to the same clip.
            for index in range(old.descriptor_bytes//8):
                entries = [struct.unpack_from('<IHBB', memory, SOUND_SLOT+index*8) for memory in memories]
                clips = [bytes(memory[address:address+pairs*2]) for memory, (address, pairs, _, _) in zip(memories, entries)]
                if entries[0][1:] != entries[1][1:] or clips[0] != clips[1]:
                    failures.append(f'{x}-{y}: sound request {index} differs');break
                requests += bool(entries[0][1])
            # Each non-sound region: the bytes the new plan writes there from
            # the region's address on, contiguously (the new plan puts no
            # sound clips in the spare ends of these regions).
            tail = new.meta['samsho4_match_sound_tail_slots'][x*n+y]
            for (name, at_old), (_, at_new) in zip(old.regions(x, y, plans[0][0]), new.regions(x, y, plans[1][0])):
                limit = {'art0': at_new+plans[1][0], 'art1': tail}.get(name, 0x400000)
                written = sorted((d, s) for _, d, s in plans[1][1] if at_new <= d < limit)
                end = at_new
                for d, s in written:
                    if d != end:break
                    end = d+s
                if end == at_new:failures.append(f'{x}-{y}: no {name} copy');continue
                size = end-at_new
                if memories[0][at_old:at_old+size] != memories[1][at_new:at_new+size]:
                    failures.append(f'{x}-{y}: {name} differs')
        print('matchup', x, 'checked', flush=True)
    # The boot plan.
    for index, (entry_old, entry_new) in enumerate(zip(old.meta['boot_plan'], new.meta['boot_plan'])):
        (so, do, no), (sn, dn, nn) = entry_old, entry_new
        if old.data[so:so+no] != new.data[sn:sn+nn]:failures.append(f'boot copy {index} differs')
    if len(old.meta['boot_plan']) != len(new.meta['boot_plan']):failures.append('boot plan length differs')
    # Story scenes and ending pages.
    scenes = [old.scenes(), new.scenes()]
    if len(scenes[0]) != len(scenes[1]):failures.append('scene count differs')
    for index, ((stage_o, art_o), (stage_n, art_n)) in enumerate(zip(*scenes)):
        if old.data[stage_o:stage_o+PAGE] != new.data[stage_n:stage_n+PAGE] or old.data[art_o:art_o+PAGE] != new.data[art_n:art_n+PAGE]:
            failures.append(f'scene {index} differs')
    pages = [old.ending_pages(), new.ending_pages()]
    if len(pages[0]) != len(pages[1]):failures.append('ending page count differs')
    for index, (po, pn) in enumerate(zip(*pages)):
        if old.data[po:po+PAGE] != new.data[pn:pn+PAGE]:failures.append(f'ending page {index} differs')
    report = dict(reference=str(old.directory), new=str(new.directory), matchups=n*n, sound_requests=requests,
                  scenes=len(scenes[1]), ending_pages=len(pages[1]),
                  archive_bytes=[len(old.data), len(new.data)], failures=failures, passed=not failures)
    (new.directory/'archive-equivalence-checks.json').write_text(json.dumps(report, indent=1)+'\n')
    for f in failures[:40]:print('FAIL', f)
    print(f'{n*n} matchups, {requests} sound requests, {len(scenes[1])} scenes, {len(pages[1])} ending pages;',
          f'archive {len(old.data):,} -> {len(new.data):,} bytes')
    print('PASS' if not failures else f'{len(failures)} failures')
    sys.exit(1 if failures else 0)


if __name__ == '__main__':main()
