"""Hot source lines in the main program, by cycles"""
import sys, os, subprocess
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import emu
e = emu.Emu(port=24830)
try:
    e.run(900); e.hold("B", 3000); e.run(150)
    e.c('PROFILE CLEAR'); e.c('PROFILE ON'); e.run(60); e.c('PROFILE OFF')
    pcs = []
    for a in range(0, 16384, 128):
        for it in e.c('READ_PROFILE %d 128' % a)['samples']:
            if it['cycles']: pcs.append((it['pc'] * 2, it['cycles']))
    out = subprocess.check_output(['avr-addr2line', '-e', emu.D + 'RoadDemo.elf'] + ['0x%x' % p for p, _ in pcs], text=True).split('\n')
    agg = {}
    for (p, c), line in zip(pcs, out):
        if 'RoadDemo.c' in line: k = line.split('/')[-1]; agg[k] = agg.get(k, 0) + c
    tot = sum(agg.values())
    print('main program cycles per frame', tot // 60)
    for k, c in sorted(agg.items(), key=lambda t: -t[1])[:30]: print('%-22s %8d %5.1f%%' % (k, c // 60, 100 * c / tot))
finally:
    e.close()
