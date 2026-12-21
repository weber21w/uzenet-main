"""Cycles per source line inside the named functions, per build"""
import sys, os, subprocess
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import emu
fns = sys.argv[1].split(',')
e = emu.Emu(port=int(os.environ.get("PORT", 24861)))
try:
    e.run(900); e.hold('B', 3000); e.run(150)
    b0 = e.w16('frames')
    e.c('PROFILE CLEAR'); e.c('PROFILE ON'); e.run(120); e.c('PROFILE OFF')
    b = e.w16('frames') - b0
    pcs = []
    for a in range(0, 32768, 128):
        for it in e.c('READ_PROFILE %d 128' % a)['samples']:
            if it['cycles'] and e.func(it['pc']) in fns: pcs.append((it['pc'] * 2, it['cycles']))
    out = subprocess.check_output(['avr-addr2line', '-e', emu.D + 'RoadDemo.elf'] + ['0x%x' % p for p, _ in pcs], text=True).split('\n')
    agg = {}
    for (p, c), line in zip(pcs, out):
        k = line.split('/')[-1].split(' ')[0]; agg[k] = agg.get(k, 0) + c
    tot = sum(agg.values()); print('total per build', tot // b)
    for k, c in sorted(agg.items(), key=lambda t: -t[1])[:22]: print('%-20s %7d' % (k, c // b))
finally:
    e.close()
