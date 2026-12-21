"""The arcade's own cast sounds of the special moves that used generic ones.

The special moves exported by samsho4_arts (and the Rage Explosion and Issen)
played the fighter's heavy-swing sound, and the direct specials of Haohmaru,
Genjuro and Kazuki their normal swing sounds. The arcade plays each move's
own voice and swishes. Every move's sounds are taken from the capture its
art was exported from: the case where it misses (the opponent idle and out of
reach), from its first field to its last, so that no impact or pain voice
enters. They become per-fighter cues (samsho4_combo_sound.Cues), started
with the move like the combination cues: (request, delay) per move.
"""
import json, struct
from pathlib import Path

from samsho4_combat import action, trace
from samsho4_sound import samples
from samsho4_specials import CHAINS, EXPLOSION, EXTRAS, FLAMES, MOVES, cases, extra_directory, rage_directory, enraged_cases, enraged_directory

ROOT = Path(__file__).resolve().parents[1]
# Fighters whose direct specials already play their own sounds (samsho4_sound).
OWN_SOUNDS = {'sogetsu', 'kyoshiro', 'shizumaru', 'charlotte', 'gaira', 'zankuro'}
ART_ROOT = ROOT/'build/special-moves/art'


def case_sources(name):
    """{(move, button, near): (capture directory, case number)} as samsho4_arts.Arts loads them."""
    directory = ART_ROOT/name
    index = {(m.name, b, d != 'far'): (directory, n) for n, (m, b, d) in enumerate(cases(name), 1)}
    for move, button in EXTRAS.get(name, ()):
        for n, near in ((1, False), (2, True)):index[move, button, near] = (extra_directory(ART_ROOT, name, move, button), n)
    for (fighter, move), buttons in CHAINS.items():
        if fighter == name:
            for button in buttons:index[move, button, True] = (extra_directory(ART_ROOT, name, move, button), 1)
    for n, (found, near) in enumerate(((m, d) for m in EXPLOSION for d in (False, True)), 1):
        index[found.name, found.buttons[0], near] = (rage_directory(ART_ROOT, name), n)
    for fighter, move in FLAMES:
        if fighter != name:continue
        found = next(m for m in MOVES[name] if m.name == move)
        for n, button in enumerate(found.buttons, 1):
            for number, near in ((n+1, False), (2*n+2, True)):
                index[move, button, near] = (extra_directory(ART_ROOT, name, move, button), number)
    for n, (found, button, distance) in enumerate(enraged_cases(name), 1):
        index[found.name, button, distance != 'far'] = (enraged_directory(ART_ROOT, name), n)
    return index


class Captures:
    def __init__(self):self.cache = {}

    def __call__(self, directory):
        if directory not in self.cache:
            data = (directory/'combat.bin').read_bytes()
            count = len({struct.unpack_from('<H', data, n)[0] for n in range(0, len(data), 520)})
            span = int((directory/'capture-fields.txt').read_text()) if (directory/'capture-fields.txt').exists() else 400
            self.cache[directory] = (samples(directory/'sound.txt', span), trace(directory, count))
        return self.cache[directory]


def cast(cues, calls, rows, start, end):
    """Add the sounds of fields [start, end) as a cue; return [request, delay]."""
    events = [v for v in calls if start-1 <= v[0] < end]
    delay = min(255, max(0, min((v[0] for v in events), default=start)-start))
    return [cues.add(events, start+delay), delay], events


def export(cues, roster, out):
    """Return the header with ss4_art_sound and ss4_direct_cue; write art-sound-reference.json."""
    arts = json.loads((out/'special-move-reference.json').read_text())
    specials = json.loads((out/'special-reference.json').read_text())
    from samsho4_special_commands import DIRECT
    load = Captures();table = [];direct = [];report = {}
    for name, _ in roster:
        cues.fighter(name);sources = case_sources(name);moves = []
        for move in MOVES[name]:
            for button in move.buttons:
                info = arts[name][f'{move.name}_{button}']
                directory, number = sources.get((move.name, button, False)) or sources[move.name, button, True]
                calls, traced = load(directory)
                rows = traced[number]
                # The move's capture must miss: no life lost while it plays.
                life = {r[0]: r[1] for r in rows}
                start, end = info['start'], info['start']+info['fields']
                whiff = all(life.get(t, life[start]) == life[start] for t in range(start, end))
                entry, events = cast(cues, calls[number], rows, start, end) if whiff else ([0, 0], [])
                table.append(entry)
                moves.append(dict(move=f'{move.name}_{button}', capture=str(directory.relative_to(ROOT)), case=number,
                                  start=start, end=end, whiff=whiff, cue=entry, events=events))
        # Direct specials that kept the normal swing sound.
        for move, button, _ in DIRECT.get(name, ()):
            proof = specials.get(name, {}).get(f'{move}_{button}')
            entry = [0, 0]
            if name not in OWN_SOUNDS and proof and 'far_case' in proof:
                source = ROOT/'build/arcade-captures/specials'/name
                calls = samples(source/'sound.txt', 400)
                start = proof['start'];entry, events = cast(cues, calls[proof['far_case']], None, start, start+proof['frames'])
                moves.append(dict(move=f'direct {move}_{button}', index=len(direct), case=proof['far_case'], start=start, cue=entry, events=events))
            direct.append(entry)
        report[name] = dict(moves=moves, cues=len(cues.entries))
    header = '#define SS4_ART_CUES 1\n'
    header += 'static const uint8_t ss4_art_sound[][2] FLASH='+json.dumps(table).replace('[', '{').replace(']', '}')+';\n'
    header += 'static const uint8_t ss4_direct_cue[][2] FLASH='+json.dumps(direct).replace('[', '{').replace(']', '}')+';\n'
    (out/'art-sound-reference.json').write_text(json.dumps(report, indent=1)+'\n')
    return header
