"""Main-program cycles per build, by function"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import emu
e = emu.Emu(port=int(sys.argv[1]) if len(sys.argv) > 1 else 24860)
try:
    e.run(900); e.start(); e.run(260); e.hold('B', 3000); e.run(150)
    b0 = e.w16('frames'); agg = e.profile(120); b = e.w16('frames') - b0
    isr = ('span_hold', 'span_dec', 'next_strip_line', 'render_strip_line', 'strip_char', 'strip_end', 'next_span_line', 'update_sound', 'hsync_pulse', '__vector_13', 'render_span_line', 'span_run', 'span_repeat', 'span_next', 'span_frame_end')
    main = {k: v for k, v in agg.items() if k not in isr and not k.startswith('ch') and 'sync' not in k and 'mix' not in k and k != 'WaitVsync'}
    tot = sum(main.values()); print('builds', b, 'in 120 frames; main cycles per build', tot // b, '; main cycles per frame', tot // 120)
    for k, v in sorted(main.items(), key=lambda t: -t[1])[:45]: print('%-22s %7d %5.1f%%' % (k, v // b, 100 * v / tot))
finally:
    e.close()
