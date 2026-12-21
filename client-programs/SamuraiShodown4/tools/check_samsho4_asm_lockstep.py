"""Play the same fights on two console builds and compare their game state.

The assembly routines in fifo_display/ss4_asm.S replace C functions on the
console only, so the native checks cannot see them. This plays CPU fights
with player one's input a fixed function of the game tick, given to each
game step at a breakpoint, recording the
combat state (game and ss4) at every tick, and each pose's unpacked row bounds and each
HUD picture, and that the audio rings hold the right stream bytes, on the build in SAMSHO4_TEST_OUT
(the reference, normally SS4_ASM=0) and on SAMSHO4_ASM_OUT, and reports the
first tick where they differ.

Usage: SAMSHO4_TEST_OUT=<C build> SAMSHO4_ASM_OUT=<asm build> check_samsho4_asm_lockstep.py
SAMSHO4_ART_FIGHTERS=a,b limits the CPU fighters (default: all thirteen).
SAMSHO4_LOCKSTEP_JOBS sets how many emulators run at once (default: every core).
SAMSHO4_LOCKSTEP_SCRIPT=2 makes player two a second, idle player instead
of the CPU, and sweeps it down for down attacks and leaps on it, the
Explosion beside it, and dropping and picking up the weapon.
SAMSHO4_LOCKSTEP_SCRIPT=1 plays the rarer paths instead, on top of the
forced knockdowns: down attacks and leaps on the downed CPU, the Rage
Explosion beside it, and throwing the weapon away and picking it up.
"""
import hashlib, json, os, re, subprocess, sys
from pathlib import Path
from build_samsho4 import ROSTER

FIELDS = int(os.environ.get('SAMSHO4_LOCKSTEP_TICKS', '2400'))
SCRIPT = os.environ.get('SAMSHO4_LOCKSTEP_SCRIPT') == '1'
IDLE = os.environ.get('SAMSHO4_LOCKSTEP_SCRIPT') == '2'
DOWN = os.environ.get('SAMSHO4_LOCKSTEP_DOWN') == '1' or SCRIPT
TAG = os.environ.get('SAMSHO4_LOCKSTEP_TAG', '')
ROWS = int(re.search(r'#define WALK_HEIGHT (\d+)', (Path(os.environ['SAMSHO4_TEST_OUT'])/'assets.h').read_text())[1])
def define(header, name):
    text = (Path(os.environ['SAMSHO4_TEST_OUT'])/header).read_text()
    return int(re.search(rf'#define {name} (0x[0-9a-fA-F]+|\d+)', text)[1], 0)
AUDIO_DIRECTORY = define('archive_assets.h', 'AUDIO_DIRECTORY_SLOT')
AUDIO_DESCRIPTORS = define('audio_assets.h', 'AUDIO_DESCRIPTOR_OFFSET')
HUD_OFFSET = int(re.search(r'#define WALK_HUD_OFFSET (\d+)', (Path(os.environ['SAMSHO4_TEST_OUT'])/'assets.h').read_text())[1])


def key(tick, toward):
    """Player one: walk in, slash, kick, crouch, jump, guard, sweep, by the tick."""
    phase = tick % 160
    if phase < 24:return toward
    if phase < 28:return 256
    if phase < 40:return 0
    if phase < 44:return 2
    if phase < 60:return 32 | (512 if 50 <= phase < 54 else 0)
    if phase < 64:return 16 | toward
    if phase < 90:return 0
    if phase < 120:return 192 ^ toward
    if phase < 124:return 1
    if phase < 140:return 32 | 1 if 130 <= phase < 134 else 0
    if phase < 148:return toward
    # A sweep (down+D), to knock the CPU down and run its recovery.
    if phase < 152:return 32 | 256
    return 32


def script(tick, toward):
    """Player one, every 120 ticks (the CPU is laid down at 60 if still
    up): walk in and sweep, then by turns a down attack or a leap on the
    fallen CPU, the Rage Explosion beside it, or the weapon thrown away
    (three L taps) and picked up again (down+B)."""
    phase = tick % 120; turn = tick // 120 % 4
    if turn == 3:
        if phase % 40 in (0, 1, 4, 5, 8, 9):return 1024
        if phase % 40 >= 16 and phase % 4 < 2:return 32 | 1
        return 32 if phase % 40 >= 16 else 0
    if phase < 32:return toward
    if phase < 36:return 32 | 256
    if turn == 0:  # Down attack: down-forward, then a slash.
        for start in (48, 64, 80):
            if start <= phase < start+4:return 32 | toward
            if start+4 <= phase < start+7:return 32 | toward | 2
    elif turn == 1:  # Leap: up and a slash on the fallen CPU.
        for start in (48, 64, 80):
            if start <= phase < start+3:return 16 | 2
    elif 40 <= phase < 43:return 770  # The Explosion, A+B+C.
    return 0


class Idle:
    """Player one against an idle player two: walk in and sweep it down
    (down-forward and kick), then by turns a down attack (down-forward,
    then a slash) or a leap (up and a slash) on it while it lies there,
    the Explosion beside it, or the weapon thrown away and picked up."""
    def __init__(self):self.turn = 0; self.start = None; self.was = 0
    def __call__(self, tick, g, toward):
        mine, theirs = g[2], g[12]
        gap = abs((g[0] | g[1] << 8)-(g[10] | g[11] << 8))
        if theirs == 15 and self.was != 15:self.start = tick
        if theirs != 15 and self.was == 15:self.turn += 1; self.start = None
        self.was = theirs
        turn = self.turn % 4
        if self.start is not None:
            n = tick-self.start
            if turn == 0:
                if gap > 40 and n < 30:return toward
                n %= 14
                return 32 | toward if n < 4 else 32 | toward | 2 if n < 7 else 0
            if turn == 1:return 16 | 2 if mine in (0, 1, 2, 3, 4) and tick % 8 < 2 else 0
            if turn == 2:return 770 if n % 40 < 3 else 0
            n %= 40
            if n in (0, 1, 4, 5, 8, 9):return 1024
            return 32 | 1 if n >= 16 and n % 4 < 2 else 32 if n >= 16 else 0
        if mine not in (0, 1, 2, 3, 4):return 0
        if gap > 30:return toward
        return 32 | toward | 256 if tick % 10 < 4 else 0


def exercise(api, symbols):
    names = [n for n, _ in ROSTER]; wanted = os.environ.get('SAMSHO4_ART_FIGHTERS', ','.join(names)).split(',')
    def read(n, size=1, off=0):return api.memory('SRAM', symbols[n]+off, size)
    def write(n, data, off=0):api.command(f'WRITE_MEM SRAM {(symbols[n]&4095)+off} '+' '.join(map(str, data)))
    def pad(port, k, n):api.command(f'SET_INPUT {port} {k} {n}'); api.frames(n)
    def tap(port, k):pad(port, 0, 5); pad(port, k, 4); api.frames(4)
    def scene(menu):
        for _ in range(1500):
            api.frames(10)
            if read('game_menu') == bytes([menu]) and read('walk_ready') == b'\1' and read('walk_error') == b'\0':return
        raise AssertionError(('Scene timeout', menu, read('game_menu'), read('walk_error')))
    size = dict(game=symbols['game.size'], ss4=symbols['ss4.size'], bounds=symbols['bounds.size'])
    traces = {}; audio_rings = {}
    scene(2); tap(0, 128); tap(0, 8); scene(1); first = True
    for name in wanted:
        cpu = names.index(name); player = (cpu+5) % len(names)
        if not first:tap(0, 4); scene(1)
        first = False
        write('game_mode', [0]); write('game_player', [player]); api.frames(8)
        tap(0, 256)
        for _ in range(60):
            api.frames(4)
            if read('game_menu') != b'\1':break
        write('game_opponent', [cpu]); write('ss4_single_battle', [7])
        for _ in range(40):
            if read('game_menu') != b'\3':break
            tap(0, 256); api.frames(20)
        scene(0); write('ss4_single_battle', [7])
        if IDLE:write('game_mode', [1]); idle = Idle()
        # Stop at every game step and give it player one's input for that
        # tick directly, so both builds see the same input at the same tick
        # however long their frames take.
        trace = {}; poses = {}; step = symbols['GameTickPair']//2
        audio = [0, 0]
        def le(data):return int.from_bytes(data, 'little')
        def sram(n, size=1, off=0):return ('SRAM', symbols[n]+off, size)
        def check_audio():
            # Three round trips: the stream state, the clip lengths, the rings.
            names = [('producer_segment', 1, 0), ('audio_music_head', 1, 0), ('audio_music_tail', 1, 0), ('music_pos', 4, 0),
                     ('music_left', 4, 0)]
            for lane in range(2):
                names += [('audio_sfx_current', 1, lane), ('audio_sfx_head', 1, lane), ('audio_sfx_tail', 1, lane),
                          ('sfx_pos', 4, lane*4), ('sfx_left', 2, lane*2)]
            v = api.reads([sram(*n) for n in names])
            lengths = api.reads([('SPIRAM', AUDIO_DIRECTORY+v[0][0]*6+4, 2)]+
                                [('SPIRAM', AUDIO_DESCRIPTORS+v[5+5*lane][0]*8+4, 2) for lane in range(2)])
            rings = [(('audio_music_ring', 0), 192, v[1][0], v[2][0], le(v[3]), le(lengths[0])*4-le(v[4]))]
            for lane in range(2):
                b = 5+5*lane
                rings.append((('audio_sfx_ring', lane*102), 102, v[b+1][0], v[b+2][0], le(v[b+3]), le(lengths[1+lane])*2-le(v[b+4])))
            # The bytes not yet played are the ones just before the stream
            # position, as far back as the current segment or effect goes.
            wanted = []
            for ring, size, head, tail, pos, done in rings:
                n = min((head-tail) % size, done)
                if n > 0:wanted += [sram(ring[0], size, ring[1]), ('SPIRAM', pos-n, n)]
            got = iter(api.reads(wanted))
            for ring, size, head, tail, pos, done in rings:
                n = min((head-tail) % size, done)
                if n <= 0:continue
                data, stream = next(got), next(got)
                audio[0 if bytes(data[(head-n+k) % size] for k in range(n)) == stream else 1] += 1
        hud = ('hud_hp', 'hud_wins', 'hud_super', 'hud_flash')
        flags = ('ss4_rage', 'ss4_rage_left', 'game_meter_flash', 'game_sfx')
        state = [sram('game', size['game']), sram('bounds_ids', 4), sram('frame_cache', 28), sram('hud_pending', 2)]
        state += [sram(n, 2) for n in hud]+[sram('hud_seconds'), sram('ss4', size['ss4'])]+[sram(n, symbols[n+'.size']) for n in flags]
        pending = []
        for _ in range(FIELDS):
            # Each tick takes few round trips: the last tick's input and the
            # step off the breakpoint (which must run before RUN_TO is read),
            # the run and a state poll, then the fixed reads.
            api.commands(pending+['STEP_INTO'])
            if not api.commands([f'RUN_TO {step}', 'GET_STATE'])[-1]['paused']:api.wait()
            v = api.reads(state); g = v[0]; tick = g[20] | g[21] << 8
            # The row bounds each fighter's current pose unpacked to. Which
            # poses get drawn depends on frame timing, so these are compared
            # by pose, not by tick.
            ids, cache = v[1], v[2]
            # HudRow draws in spare time, so the HUD is also compared by what
            # it shows: once no row is pending, its six rows in SPI RAM.
            shown = v[3] == b'\0\0'
            more = [sram('bounds', cache[owner*14+4]*2, (4+owner)*ROWS*2) for owner in range(2)]
            got = api.reads(more+([('SPIRAM', HUD_OFFSET, 480)] if shown else []))
            for owner in range(2):
                poses[f'{owner}:{ids[owner*2] | ids[owner*2+1] << 8}:{cache[owner*14+4]}'] = hashlib.sha1(got[owner]).hexdigest()[:16]
            if shown:poses['hud:'+b''.join(v[4:9]).hex()] = hashlib.sha1(got[2]).hexdigest()[:16]
            if tick % 8 == 0:check_audio()
            trace[tick] = (g + v[9] + b''.join(v[10:])).hex()
            toward = 128 if g[0]+256*g[1] < g[10]+256*g[11] else 64
            # SAMSHO4_LOCKSTEP_DOWN=1 lays the CPU down every 120 ticks, so its
            # get-up choice runs (fights rarely leave it lying down).
            if DOWN and tick % 120 == 60 and g[12] not in (7, 14, 15, 16):
                write('game', [15, 0], 12)
            k = idle(tick, g, toward) if IDLE else (script if SCRIPT else key)(tick, toward)
            pending = [f'WRITE_REG 24 {k & 255}', f'WRITE_REG 25 {k >> 8}']+(['WRITE_REG 22 0', 'WRITE_REG 23 0'] if IDLE else [])
        if pending:api.commands(pending); pending = []
        traces[name] = trace; traces[name+'/poses'] = poses; audio_rings[name] = audio; print(name, len(trace), 'ticks', flush=True)
        pad(0, 0, 4)
        if IDLE:write('game_mode', [0])
    return dict(passed=True, traces=traces, audio=audio_rings)


def compare(reference, candidate):
    report = []
    for name, ref in reference['traces'].items():
        got = candidate['traces'].get(name, {})
        common = sorted(set(ref) & set(got), key=lambda t:int(t) if t.isdigit() else t)
        first = next((t for t in common if ref[t] != got[t]), None)
        entry = dict(fighter=name, ticks=len(common), first_difference=first)
        if first is not None:
            a, b = bytes.fromhex(ref[first]), bytes.fromhex(got[first])
            entry['bytes'] = [(i, a[i], b[i]) for i in range(len(a)) if a[i] != b[i]][:16]
        report.append(entry)
    return report


if __name__ == '__main__':
    if os.environ.get('SAMSHO4_LOCKSTEP_CHILD') == '1':
        import check_samsho4 as checks
        def load(path):
            out = {}
            for line in Path(path).read_text().splitlines():
                parts = line.split()
                if len(parts) == 4:out[parts[3]+'.size'] = int(parts[1], 16)
            return out
        extra = load(checks.OUT/'SFA2-walk.sym')
        checks.exercise = lambda api, symbols:exercise(api, {**symbols, **extra})
        checks.main(os.environ['SAMSHO4_LOCKSTEP_REPORT'])
        sys.exit(0)
    # Both builds, and groups of fighters, play at once on separate emulators
    # (SAMSHO4_LOCKSTEP_JOBS of them, default every core). Each group starts
    # from the menu, so a fighter's trace can differ from a one-group run, but
    # both builds play the same groups.
    names = os.environ.get('SAMSHO4_ART_FIGHTERS', ','.join(n for n, _ in ROSTER)).split(',')
    jobs = max(1, int(os.environ.get('SAMSHO4_LOCKSTEP_JOBS', str(os.cpu_count() or 2))))
    count = max(1, min(len(names), jobs//2))
    groups = [names[g::count] for g in range(count)]
    runs = {}; children = []
    for tag, out in (('reference', os.environ['SAMSHO4_TEST_OUT']), ('asm', os.environ['SAMSHO4_ASM_OUT'])):
        report = f'lockstep-{tag}{TAG}.json'
        # SAMSHO4_LOCKSTEP_REUSE=1 keeps a reference trace already recorded.
        if tag == 'reference' and os.environ.get('SAMSHO4_LOCKSTEP_REUSE') == '1' and (Path(out)/report).exists():
            runs[tag] = json.loads((Path(out)/report).read_text()); continue
        for g, group in enumerate(groups):
            part = f'lockstep-{tag}{TAG}-part{g}.json' if count > 1 else report
            env = {**os.environ, 'SAMSHO4_LOCKSTEP_CHILD':'1', 'SAMSHO4_LOCKSTEP_REPORT':part, 'SAMSHO4_ART_FIGHTERS':','.join(group),
                   'SAMSHO4_TEST_OUT':out, 'SAMSHO4_ROM':str(Path(out)/'SAMSHO4.uze')}
            children.append((tag, out, report, part, subprocess.Popen([sys.executable, __file__], env=env, stdout=subprocess.DEVNULL)))
    for tag, out, report, part, child in children:
        if child.wait():raise SystemExit(f'lockstep {tag} {part} failed')
    for tag, out, report, part, _ in children:
        got = json.loads((Path(out)/part).read_text()); merged = runs.setdefault(tag, dict(passed=True, traces={}, audio={}))
        merged['traces'].update(got['traces']); merged['audio'].update(got['audio'])
        if part != report:(Path(out)/part).unlink()
    for tag, out, report, part, _ in children:
        if part != report:(Path(out)/report).write_text(json.dumps(runs[tag])+'\n')
    result = compare(runs['reference'], runs['asm'])
    # Every audio ring check on the assembly build must find the ring holding
    # exactly the stream bytes before its position.
    for name, (good, bad) in runs['asm'].get('audio', {}).items():
        result.append(dict(fighter=name+'/audio', ticks=good, first_difference=None if not bad else f'{bad} bad rings'))
    passed = all(r['first_difference'] is None and r['ticks'] > (10 if r['fighter'].endswith(('/poses', '/audio')) else 100) for r in result)
    (Path(os.environ['SAMSHO4_ASM_OUT'])/f'asm-lockstep{TAG}-checks.json').write_text(json.dumps(dict(passed=passed, cases=result), indent=2)+'\n')
    for r in result:print(r)
    print('passed' if passed else 'FAILED')
    sys.exit(0 if passed else 1)
