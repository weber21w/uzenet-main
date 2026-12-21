"""Hottest instructions of one function, per build, with addr2line"""
import sys, os, subprocess
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import emu
fn = sys.argv[1]
e = emu.Emu(port=24868)
try:
    e.run(900); e.hold('B', 3000); e.run(150)
    b0 = e.w16('frames'); e.c('PROFILE CLEAR'); e.c('PROFILE ON'); e.run(120); e.c('PROFILE OFF'); b = e.w16('frames') - b0
    pcs = []
    for a in range(0, 16384, 128):
        for it in e.c('READ_PROFILE %d 128' % a)['samples']:
            if it['cycles'] and e.func(it['pc']) == fn: pcs.append((it['pc'] * 2, it['cycles'] // b, it['hits'] // b))
finally:
    e.close()
dis = {}
for l in subprocess.check_output(['avr-objdump', '-d', '-l', emu.D + 'RoadDemo.elf'], text=True).split('\n'):
    if l.startswith('/') : src = l.split('/')[-1]
    elif ':' in l and l.strip()[:1] in '0123456789abcdef':
        try: dis[int(l.split(':')[0], 16)] = (src, l.split('\t', 2)[-1].strip())
        except Exception: pass
agg = {}
for p, c, h in pcs: s = dis.get(p, ('?', ''))[0]; agg[s] = agg.get(s, 0) + c
print('total', sum(c for _, c, _ in pcs))
for k, c in sorted(agg.items(), key=lambda t: -t[1])[:20]: print('%7d %s' % (c, k))
