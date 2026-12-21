"""Remaining Slash special moves: arcade inputs, capture plan and case index.

Commands were checked in the ROM with probe_samsho4_moves.py. The super input
is back, forward, down-forward, down + AB while enraged; the mash moves need
about one slash every six fields.
"""
from dataclasses import dataclass


@dataclass(frozen=True)
class Move:
    name: str
    motion: str
    buttons: tuple
    setup: str = 'ground'
    gaps: tuple = (35,)          # Contact distance in pixels, per button.

    def gap(self, n):return self.gaps[min(n, len(self.gaps)-1)]


def ground(name, motion, buttons='ABC', *gaps, setup='ground'):
    return Move(name, motion, tuple(buttons), setup, gaps or (35,))


def chord(name, motion, buttons, setup='ground', *gaps):
    return Move(name, motion, (buttons,), setup, gaps or (35,))


def rage(name, gap=35):return chord(name, '4632', 'AB', 'rage', gap)


MOVES = {
    'jubei': (ground('suigetsutou', '236'), ground('nikkakuratou', '623'),
              ground('hassouhappa', '5', 'ABC', 60, setup='rapid'), rage('zetsu_suigetsutou')),
    'ukyo': (ground('sasameyuki', '214', 'ABCD'), ground('tsubamegaeshi', '41236', 'ABC', 20, setup='air'),
             ground('oborogatana', '236'), rage('tsubamerokuren')),
    'hanzo': (ground('bakuenryu', '214'), ground('kagebunshin', '641236', 'AB'),
              chord('migawari_tenbu', '5', 'AC', 'hurt'), chord('migawari_chizan', '5', 'BD', 'hurt'),
              chord('utsusemi_tenbu', '63214', 'AC'), chord('utsusemi_chizan', '63214', 'BD'),
              ground('reppushuriken', '41236', 'ABC', 90, setup='air'),
              ground('mozuotoshi', '623', 'ABC', 20, setup='close'),
              ground('mozuotoshi_hayate', '623', 'ABC', setup='run'), rage('mijingakure')),
    'amakusa': (ground('oumagatoki', '236', 'D'), ground('oumagatoki_ushiro', '214', 'D'),
                ground('shireijin', '236'), ground('nyumetsuseyo', '623', 'A'),
                ground('tenshohouohjin', '214', 'ABC', 35, 155, 220), ground('shokidan', '623', 'D'),
                rage('kyomeijisatsujin')),
    'kazuki': (ground('shakunetsukon', '236', 'A'), ground('daibakusatsu', '623', 'A', 20, setup='close'),
               ground('enmetsu', '421', 'B'), ground('saien', '214', 'A'),
               ground('shakunetsukon_flame', '236', 'BCD', setup='flame'),
               ground('daibakusatsu_flame', '623', 'BCD', 20, setup='flame'), rage('bakubou_kaengeki')),
    'haohmaru': (ground('shippu_kogetsuzan', '623', 'ABC', 100, setup='run'), rage('tenha_fujinzan')),
    'genjuro': (ground('sanrensatsu', '236'), ground('sanren_second', '236', setup='chain'),
                ground('sanren_third', '236', setup='chain'), ground('oukazan', '214'),
                ground('kurenai', '421', 'ABC', 148, 172, 197),
                ground('shizukujin', '623', 'D', 20, setup='close'), rage('gokouzan')),
    'sogetsu': (ground('gekko', '623', 'ABC', 35, 163, 258), ground('fugetsu', '236', 'ABCD', 78, 136, 195, 253),
                rage('shoha_fugetsuzan')),
    'kyoshiro': (ground('kaenkyokubu', '421'), ground('chobijishi', '214', 'ABC', 155, 35, 35),
                 ground('chikemurikuruwa', '2', 'A', setup='air'), ground('gamajigoku', '236', 'D'),
                 ground('ootsunami', '236'), rage('oni_no_mai', 155)),
    'shizumaru': (ground('kirisamejin', '236'), ground('samidaregiri', '214'), ground('hisamegaeshi', '236', 'D'),
                  chord('shin_uryukyorakuzan', '5', 'D', 'charge', 100), rage('bouukyoufuzan')),
    'charlotte': (ground('splash_fount', '5', 'ABC', 60, setup='rapid'), ground('tri_slash', '236'), rage('splash_gradation')),
    'gaira': (ground('buchinomeshi', '2', 'A', setup='air'), ground('jishingan', '252', 'A'),
              ground('midareuchi', '236', 'A'), ground('tsukamuzo_kumitenjo', '421', 'A', setup='escape30'),
              ground('tsukamuzo', '421', 'BC'), rage('kenbu')),
    'zankuro': (ground('gale_slash', '236'), ground('immovable_force', '623', 'D'), rage('infinity_cannon')),
}
# Every fighter's Rage Explosion (A+B+C, once a match) and the Issen it allows
# (B+C+D). The Explosion animation lasts 80 to 111 fields before Issen is accepted.
# Both are captured apart from the main plan (see capture_rage).
EXPLOSION = (chord('rage_explosion', '5', 'ABC', 'explode'), chord('issen', '5', 'BCD', 'issen'))
for _name in MOVES:MOVES[_name] += EXPLOSION

# With a full Rage gauge these specials play other actions: Haohmaru's, Genjuro's
# and Shizumaru's rising slashes gain a phase, the others change for every button.
# Found by pressing each motion with A, B, C and A+B in Rage and not (MAME); the
# same input step out of Rage plays the plain move, so the gauge is the cause.
# Captured apart from the main plan with the 'rage' setup, which fills the gauge.
def enraged(name, motion, buttons='ABC', *gaps):return Move(name, motion, tuple(buttons), 'enraged', gaps or (35,))


ENRAGED = {'haohmaru': (enraged('kogetsuzan_rage', '623'),), 'genjuro': (enraged('kouyokujin_rage', '623'),),
           'jubei': (enraged('nikkakuratou_rage', '623', 'A'),), 'shizumaru': (enraged('baiuensatsujin_rage', '623'),),
           'kazuki': (enraged('daibakusatsu_rage', '623', 'A'),), 'kyoshiro': (enraged('kaenkyokubu_rage', '421', 'A'),),
           'charlotte': (enraged('tri_slash_rage', '236', 'A'),), 'hanzo': (enraged('bakuenryu_rage', '214', 'A'),),
           'amakusa': (enraged('shireijin_rage', '236'),), 'zankuro': (enraged('break_down_slash_rage', '623', 'A'),)}
for _name, _moves in ENRAGED.items():MOVES[_name] += _moves


def enraged_cases(name):
    """(move, button, distance) of the enraged capture, in case order: far, then near."""
    return [(m, b, d) for m in ENRAGED.get(name, ()) for n, b in enumerate(m.buttons) for d in ('far', f'gap{m.gap(n)}')]


def cases(fighter):
    """Every capture: a whiff against a distant invulnerable target, then contact."""
    result = []
    for move in MOVES[fighter]:
        if move.setup in ('chain', 'flame', 'explode', 'issen', 'enraged'):continue
        for n, button in enumerate(move.buttons):
            if move.setup != 'hurt':result.append((move, button, 'far'))
            result.append((move, button, f'gap{move.gap(n)}'))
    return result


def plan(fighter):
    return ','.join(f'{m.motion}:{b}:{d}:{m.setup}' for m, b, d in cases(fighter))


# Helper slots still animating from the previous case hide a move's own helper.
# Other helpers use only body colors, which the main capture takes no pictures
# of. Both are captured alone and replace the same cases of the main capture.
EXTRAS = {'kyoshiro': (('kaenkyokubu', 'C'), *(('ootsunami', b) for b in 'ABC')),
          'shizumaru': tuple(('kirisamejin', b) for b in 'ABC'),
          'amakusa': tuple((m, b) for m in ('shireijin', 'tenshohouohjin') for b in 'ABC')}


# Follow-up slashes only exist after the previous one connects. Each entry has
# the input start fields of its whole chain: motion directions, then a slash.
CHAINS = {('genjuro', 'sanren_second'): {'A': ((34, 'A'), (68, 'A')), 'B': ((34, 'B'), (79, 'B')), 'C': ((34, 'C'), (81, 'C'))},
          ('genjuro', 'sanren_third'): {b: ((34, 'A'), (68, 'A'), (102, b)) for b in 'ABC'}}


# Kazuki's saien stores up to three flames for the rest of the match. B, C and D
# of these two moves spend one, two and three of them; A never does. The value
# is the setup of the plain move.
FLAMES = {('kazuki', 'shakunetsukon_flame'): 'ground', ('kazuki', 'daibakusatsu_flame'): 'close'}


def capture_flames(name, move, button, output):
    """Store the flames, whiff, store them again, then connect."""
    from build_samsho4 import capture
    from samsho4_combat import trace
    directory = extra_directory(output, name, move, button); found = next(m for m in MOVES[name] if m.name == move)
    count = 'BCD'.index(button)+1; setup = FLAMES[name, move]; store = ['214:A:far:ground']*count
    text = ','.join([*store, f'{found.motion}:{button}:far:{setup}', *store, f'{found.motion}:{button}:gap{found.gap(0)}:{setup}'])
    if (directory/'children.bin').exists():return directory
    directory.parent.mkdir(parents=True, exist_ok=True)
    capture(directory, 'capture_samsho4_combat.lua', 60+8*(2*count+2), SAMSHO4_FIGHTER=name, SAMSHO4_CASE_FIELDS='400',
            SAMSHO4_SPECIAL_PLAN=text, SAMSHO4_SPECIAL_DELAY='1', SAMSHO4_SPECIAL_INVULNERABLE='1',
            SAMSHO4_VISUAL_CAPTURE='1', SAMSHO4_VISUAL_ALWAYS='1', SAMSHO4_CHILD_TRACE='1')
    trace(directory, 2*count+2)
    return directory


def capture_chain(name, move, button, output):
    from build_samsho4 import capture
    from samsho4_combat import trace
    directory = extra_directory(output, name, move, button)
    if (directory/'children.bin').exists():return directory
    directory.parent.mkdir(parents=True, exist_ok=True)
    masks = dict(A=24, B=40, C=72)
    events = ','.join(f'{t}-{t+3}:2:0,{t+3}-{t+6}:10:0,{t+6}-{t+8}:8:0,{t+8}-{t+11}:{masks[b]}:0' for t, b in CHAINS[name, move][button])
    capture(directory, 'capture_samsho4_combat.lua', 68, SAMSHO4_FIGHTER=name, SAMSHO4_CASE_FIELDS='400',
            SAMSHO4_SPECIAL_PLAN='5:A:gap35:ground', SAMSHO4_SPECIAL_DELAY='1', SAMSHO4_TIMELINES=events,
            SAMSHO4_VISUAL_CAPTURE='1', SAMSHO4_VISUAL_ALWAYS='1', SAMSHO4_CHILD_TRACE='1')
    trace(directory, 1)
    return directory


def extra_directory(output, name, move, button):return output.parent/'extra'/f'{name}-{move}-{button}'


def capture_extra(name, move, button, output):
    from build_samsho4 import capture
    from samsho4_combat import trace
    directory = extra_directory(output, name, move, button); found = next(m for m in MOVES[name] if m.name == move)
    text = ','.join(f'{found.motion}:{button}:{d}:{found.setup}' for d in ('far', f'gap{found.gap(found.buttons.index(button))}'))
    if (directory/'children.bin').exists():return directory
    directory.parent.mkdir(parents=True, exist_ok=True)
    capture(directory, 'capture_samsho4_combat.lua', 76, SAMSHO4_FIGHTER=name, SAMSHO4_CASE_FIELDS='400',
            SAMSHO4_SPECIAL_PLAN=text, SAMSHO4_SPECIAL_DELAY='1', SAMSHO4_SPECIAL_INVULNERABLE='1',
            SAMSHO4_VISUAL_CAPTURE='1', SAMSHO4_VISUAL_ALWAYS='1', SAMSHO4_CHILD_TRACE='1')
    trace(directory, 2)
    return directory


def rage_directory(output, name):return output.parent/'extra'/f'{name}-rage'


def capture_rage(name, output):
    """Explosion far and near, then Issen far and near; the gauge is reset per case."""
    from build_samsho4 import capture
    from samsho4_combat import trace
    directory = rage_directory(output, name)
    if (directory/'children.bin').exists():return directory
    directory.parent.mkdir(parents=True, exist_ok=True)
    text = ','.join(f'5:{m.buttons[0]}:{d}:{m.setup}' for m in EXPLOSION for d in ('far', 'gap35'))
    capture(directory, 'capture_samsho4_combat.lua', 100, SAMSHO4_FIGHTER=name, SAMSHO4_CASE_FIELDS='400',
            SAMSHO4_SPECIAL_PLAN=text, SAMSHO4_SPECIAL_DELAY='1', SAMSHO4_SPECIAL_INVULNERABLE='1',
            SAMSHO4_VISUAL_CAPTURE='1', SAMSHO4_VISUAL_ALWAYS='1', SAMSHO4_CHILD_TRACE='1', SAMSHO4_RAGE_RESET='1')
    trace(directory, 4)
    return directory


def enraged_directory(output, name):return output.parent/'extra'/f'{name}-enraged'


def capture_enraged(name, output):
    from build_samsho4 import capture
    from samsho4_combat import trace
    plan = enraged_cases(name)
    if not plan:return None
    directory = enraged_directory(output, name)
    text = ','.join(f'{m.motion}:{b}:{d}:rage' for m, b, d in plan)
    if (directory/'children.bin').exists() and (directory/'plan.txt').exists() and (directory/'plan.txt').read_text() == text:return directory
    if directory.exists():
        import shutil;shutil.rmtree(directory)
    directory.parent.mkdir(parents=True, exist_ok=True)
    capture(directory, 'capture_samsho4_combat.lua', 60+8*len(plan), SAMSHO4_FIGHTER=name, SAMSHO4_CASE_FIELDS='400',
            SAMSHO4_SPECIAL_PLAN=text, SAMSHO4_SPECIAL_DELAY='1', SAMSHO4_SPECIAL_INVULNERABLE='1',
            SAMSHO4_VISUAL_CAPTURE='1', SAMSHO4_VISUAL_ALWAYS='1', SAMSHO4_CHILD_TRACE='1')
    trace(directory, len(plan)); (directory/'plan.txt').write_text(text)
    return directory


def capture_fighter(name, output):
    import shutil
    from build_samsho4 import capture
    from samsho4_combat import trace
    for move, button in EXTRAS.get(name, ()):capture_extra(name, move, button, output)
    for (fighter, move), buttons in CHAINS.items():
        if fighter == name:
            for button in buttons:capture_chain(name, move, button, output)
    for fighter, move in FLAMES:
        if fighter == name:
            for button in 'BCD':capture_flames(name, move, button, output)
    capture_rage(name, output)
    capture_enraged(name, output)
    directory = output/name; text = plan(name); count = len(cases(name))
    if (directory/'complete').exists() and (directory/'complete').read_text() == text:return directory
    if directory.exists():shutil.rmtree(directory)
    directory.parent.mkdir(parents=True, exist_ok=True)
    capture(directory, 'capture_samsho4_combat.lua', 60+count*(12 if name == 'shizumaru' else 8), SAMSHO4_FIGHTER=name,
            SAMSHO4_CASE_FIELDS='600' if name == 'shizumaru' else '400', SAMSHO4_SPECIAL_PLAN=text,
            SAMSHO4_SPECIAL_DELAY='1', SAMSHO4_SPECIAL_INVULNERABLE='1', SAMSHO4_VISUAL_CAPTURE='1',
            SAMSHO4_CHILD_TRACE='1', SAMSHO4_RAPID_PERIOD='6', SAMSHO4_RAPID_FIELDS='100', SAMSHO4_CHARGE_FIELDS='100')
    trace(directory, count); (directory/'complete').write_text(text)
    return directory


if __name__ == '__main__':
    import argparse, concurrent.futures
    from pathlib import Path
    root = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=root/'build/special-moves/art')
    parser.add_argument('--fighters', nargs='*', default=list(MOVES)); parser.add_argument('--workers', type=int, default=4)
    args = parser.parse_args(); out = args.output.resolve()
    with concurrent.futures.ThreadPoolExecutor(args.workers) as pool:
        for directory in pool.map(lambda n:capture_fighter(n, out), args.fighters):print('Captured', directory.name, flush=True)
