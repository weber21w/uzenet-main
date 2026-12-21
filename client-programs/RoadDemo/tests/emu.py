"""Headless CUzeboxEX driven through its TCP API, for RoadDemo's tests"""
import subprocess, sys, os, shutil, tempfile, bisect
sys.path.insert(0, os.path.expanduser('~/cuzebox-dev-green-led/tools')); sys.dont_write_bytecode = True
from cuzebox_api import CUzeBoxApi
HERE = os.path.dirname(os.path.abspath(__file__))
D = os.environ.get('ROAD_BUILD', os.path.join(HERE, '..', 'default')) + '/'
G = 'RoadDemo'
EMU = os.path.expanduser('~/dev/uzebox-master/tools/CUzeboxEX/cuzebox')
B = dict(B=1, Y=2, SEL=4, START=8, UP=16, DOWN=32, LEFT=64, RIGHT=128, A=256, X=512, L=1024, R=2048)

class Emu:
    def __init__(s, port=24777):
        s.dir = tempfile.mkdtemp(prefix='roaddemo-')
        run = s.dir + '/'
        shutil.copy(D + G + '.uze', run); shutil.copy(D + G + '.elf', run)
        s.p = subprocess.Popen([EMU, '--headless', '--paused', '--unthrottled', '--data-dir', run, '--api-port', str(port), run + G + '.uze'],
                               cwd=run, stdout=open(run + 'emu.log', 'w'), stderr=subprocess.STDOUT)
        s.a = CUzeBoxApi(port=port, timeout=60); s.a.wait_ready()
        s.sym, s.fn = {}, []
        for l in subprocess.check_output(['avr-nm', '-n', D + G + '.elf'], text=True).split('\n'):
            f = l.split()
            if len(f) == 3 and f[0].startswith('0080'): s.sym[f[2]] = int(f[0], 16) - 0x800000
            elif len(f) == 3 and f[1] in 'tTW': s.fn.append((int(f[0], 16), f[2]))
        s.fa = [a for a, _ in s.fn]
    def c(s, t): return s.a.command(t)
    def run(s, n):
        r = s.c('RUN_FRAMES %d' % n)
        if not r.get('ok'): raise Exception(r)
        s.a.wait_run_complete(120)
    def hold(s, buttons, frames, pl=0):
        m = sum(B[k] for k in buttons.split('+')) if buttons else 0
        s.c('SET_INPUT %d %d %d' % (pl, m, frames))
    def start(s):
        """from the menu, through the setup screen, to a race against the computer"""
        s.hold('B', 3); s.run(10); s.hold('B', 3)
    def rd(s, name, n=1, off=0): return s.c('READ_MEM SRAM %d %d' % (s.sym[name] + off, n))['values']
    def w16(s, name): v = s.rd(name, 2); return v[0] | v[1] << 8
    def wr(s, name, vals, off=0): s.c('WRITE_MEM SRAM %d %s' % (s.sym[name] + off, ' '.join(map(str, vals))))
    def shot(s, path): s.c('SCREENSHOT ' + os.path.abspath(path))
    def func(s, pcw):
        i = bisect.bisect_right(s.fa, pcw * 2) - 1; return s.fn[i][1] if i >= 0 else '?'
    def profile(s, frames):
        """cycles per function over some frames"""
        s.c('PROFILE CLEAR'); s.c('PROFILE ON'); s.run(frames); s.c('PROFILE OFF')
        agg = {}
        for a in range(0, 32768, 128):
            for it in s.c('READ_PROFILE %d 128' % a)['samples']:
                if it['cycles']: n = s.func(it['pc']); agg[n] = agg.get(n, 0) + it['cycles']
        return agg
    def close(s):
        try: s.c('QUIT')
        except Exception: pass
        s.p.terminate(); s.p.wait(); shutil.rmtree(s.dir, ignore_errors=True)
