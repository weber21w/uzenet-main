"""Boot RoadDemo, drive with B held, report build timing and take screenshots"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import emu
OUT = sys.argv[1] if len(sys.argv) > 1 else '.'
e = emu.Emu(port=int(sys.argv[2]) if len(sys.argv) > 2 else 24820)
try:
    e.run(900)  # the bootloader first
    f0, l0 = e.w16('frames'), e.w16('late_frames')
    e.hold('B', 2000); e.run(240)
    b = e.w16('frames') - f0
    print('in 240 frames: builds %d (%.1f fps), %.2f vsyncs per build, ring max %d bytes, speed %d, corner %d' % (
          b, b / 4, (e.w16('late_frames') - l0) / max(b, 1), e.w16('buf_used_max'), e.w16('speed'), e.rd('cam_cnr')[0]))
    e.shot(os.path.join(OUT, 'road1.png'))
    e.hold('B+RIGHT', 40); e.run(40); e.hold('B', 2000); e.run(200); e.shot(os.path.join(OUT, 'road2.png'))
    print('corner', e.rd('cam_cnr')[0], 'builds total', e.w16('frames') - f0)
    if '-p' in sys.argv:
        agg = e.profile(60); tot = sum(agg.values())
        for n, c in sorted(agg.items(), key=lambda t: -t[1])[:14]: print('%-24s %9d %5.1f%%' % (n, c, 100 * c / tot))
finally:
    e.close()
