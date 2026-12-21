"""Play single-player fights against the CPU on the packed ROM in CUzeBox.

Player one plays a simple pattern (walks in, slashes, jumps); the CPU must
use special moves and guard without a loading error. With
SAMSHO4_LEGACY_EMULATOR=1 the stack gap is measured instead of pictures.
SAMSHO4_ART_FIGHTERS=a,b limits the CPU fighters; SAMSHO4_CPU_BATTLE sets the
ladder position (default 7, the hardest).
"""
import os, re
from pathlib import Path
from PIL import Image, ImageDraw
import check_samsho4 as checks
from build_samsho4 import ROSTER

G_FIREBALL, G_UPPERCUT, G_BLOCK, G_CROUCH_BLOCK, SS4_G_COMBO, SS4_G_WEAPON, SS4_G_ART = 8, 9, 6, 13, 31, 32, 34
FIELDS = 3600


def route_lengths():
    """Battles in each story fighter's single-play route (the stage comes from its pages)."""
    text = (Path(__file__).resolve().parents[1]/'fifo_display/samsho4_frontend_tables.h').read_text()
    route = re.search(r'ss4_single_route\[\][^{]*\{([^}]*)\}', text).group(1)
    return [len(r.strip(',').split(',')) for r in route.replace(' ', '').split('255') if r.strip(',')]


def exercise(api, symbols):
    names = [n for n, _ in ROSTER]; wanted = os.environ.get('SAMSHO4_ART_FIGHTERS', ','.join(names)).split(',')
    battle = int(os.environ.get('SAMSHO4_CPU_BATTLE', '7')); legacy = os.environ.get('SAMSHO4_LEGACY_EMULATOR') == '1'
    cases = []; lengths = route_lengths()

    def read(n, size=1, off=0):return api.memory('SRAM', symbols[n]+off, size)
    def write(n, data, off=0):api.command(f'WRITE_MEM SRAM {(symbols[n]&4095)+off} '+' '.join(map(str, data)))
    def pad(port, key, n=4):api.command(f'SET_INPUT {port} {key} {n}'); api.frames(n)
    def tap(port, key):pad(port, 0, 5); pad(port, key, 4); api.frames(4)

    def scene(menu):
        for _ in range(1500):
            api.frames(10)
            if read('game_menu') == bytes([menu]) and read('walk_ready') == b'\1' and read('walk_error') == b'\0':return
        raise AssertionError(('Scene timeout', menu, read('game_menu'), read('walk_error')))

    scene(2); tap(0, 128); tap(0, 8); scene(1); first = True
    for name in wanted:
        cpu = names.index(name); player = (cpu+5) % len(names)
        if not first:tap(0, 4); scene(1)
        first = False
        # Single play: the route chooses the opponent, so set both after confirming.
        write('game_mode', [0]); write('game_player', [player]); api.frames(8)
        tap(0, 256)
        for _ in range(60):
            api.frames(4)
            if read('game_menu') != b'\1':break
        # A battle past the player's route would draw a stage from another fighter's pages.
        fight = min(battle, lengths[player]-1) if player < len(lengths) else battle
        write('game_opponent', [cpu]); write('ss4_single_battle', [fight])
        for _ in range(40):  # The story page before the fight waits for a press.
            if read('game_menu') != b'\3':break
            tap(0, 256); api.frames(20)
        scene(0); write('ss4_single_battle', [fight])
        if legacy:api.command('STACK_PROBE CLEAR')
        seen = set(); frames = []; field = 0; start_hp = 252; low_hp = 252
        while field < FIELDS:
            g = read('game', 20)
            # Player one: walk in, slash hard, jump in now and then.
            toward = 128 if g[0]+256*g[1] < g[10]+256*g[11] else 64
            phase = field % 96
            key = 256 if phase < 4 else (16 | toward) if 40 <= phase < 44 else 2 if 60 <= phase < 64 else toward if phase < 30 else 0
            pad(0, key, 4); field += 4
            g = read('game', 20); seen.add(g[12]); low_hp = min(low_hp, g[5])
            if not legacy and field % 600 == 0:
                path = checks.OUT/f'cpu-shot-{name}.png'; api.screenshot(path); frames.append(Image.open(path).convert('RGB').copy())
        case = dict(fighter=name, opponent=names[player], battle=read('ss4_single_battle')[0],
                    special=bool(seen & {G_FIREBALL, G_UPPERCUT, SS4_G_ART}), guard=bool(seen & {G_BLOCK, G_CROUCH_BLOCK}),
                    combo=SS4_G_COMBO in seen, weapon=SS4_G_WEAPON in seen, damage_dealt=start_hp-low_hp,
                    states=sorted(seen), error=read('walk_error')[0], missed=read('walk_missed')[0])
        if legacy:
            stack = api.command('STACK_PROBE')
            case.update(stack_gap=stack['minimum_sp']+1-(symbols['__bss_end'] & 65535), stack_pc=stack['word_pc']*2)
        elif frames:
            w, h = frames[0].size; w, h = w//2, h//2
            page = Image.new('RGB', (w*len(frames), h+12)); draw = ImageDraw.Draw(page)
            draw.text((2, 0), f"CPU {name} vs {names[player]} special={case['special']} guard={case['guard']}", fill='white')
            for c, image in enumerate(frames):page.paste(image.resize((w, h)), (c*w, 12))
            page.save(checks.OUT/f'cpu-sheet-{name}.png'); (checks.OUT/f'cpu-shot-{name}.png').unlink()
        cases.append(case); print(case, flush=True)
        pad(0, 0, 4)
    return dict(passed=all(c['special'] and c['damage_dealt'] and not c['error'] for c in cases), cases=cases)


if __name__ == '__main__':
    checks.exercise = exercise; checks.main('cpu-avr-checks.json')
