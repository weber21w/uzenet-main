"""Validate every row span_rows points at: runs >= 2 pixels, adding up to 240"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import emu
ROW0 = 7  # SPAN_ROW0(videoMode.def.h): rows above it are not shown, span_rows[] starts there
e = emu.Emu(port=int(sys.argv[1]) if len(sys.argv) > 1 else 24842)
try:
    e.run(900); e.hold('B', 2000); e.run(int(sys.argv[2]) if len(sys.argv) > 2 else 200)
    ptr = e.rd('span_rows', 176, 0); base = e.sym['span_buf']
    bad = 0
    for r in range(ROW0, 88):
        a = ptr[2*r] | ptr[2*r+1] << 8
        hdr = e.c('READ_MEM SRAM %d 140' % (a - 0x100 if a >= 0x100 else a))['values'] if False else None
        v = e.c('READ_MEM SRAM %d 140' % a)['values']
        n = v[0]; runs = [(v[1+2*i], v[2+2*i] + 1) for i in range(min(n, 69))]
        tot = sum(l for _, l in runs)
        if tot != 240 or any(l < 2 for _, l in runs) or n == 0:
            bad += 1; print('row', r, 'at', hex(a), 'off', a - base, 'n', n, 'sum', tot, runs[:6])
        elif r % 11 == 0: print('row', r, 'ok off', a - base, 'n', n, runs[:5])
    print('bad rows', bad, 'span_line0', e.rd('span_line0')[0], 'sym span_buf', hex(base), 'span_rows', hex(e.sym['span_rows']))
finally:
    e.close()
