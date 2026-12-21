"""Drive a whole lap, steering to stay on the road: timing, ring and stack"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import emu
OUT = sys.argv[1] if len(sys.argv) > 1 else '.'
e = emu.Emu(port=int(sys.argv[2]) if len(sys.argv) > 2 else 24870)
try:
    e.run(900)
    f0, l0 = e.w16('frames'), e.w16('late_frames')
    shots = 0
    for step in range(150):  # 150 x 20 frames
        x = e.w16('cam_x'); x = x - 65536 if x > 32767 else x
        e.hold('B' + ('+LEFT' if x > 200 else '+RIGHT' if x < -200 else ''), 20); e.run(20)
        if step % 30 == 15 and shots < 5:
            e.shot(os.path.join(OUT, 'lap%d.png' % shots)); shots += 1
    b = e.w16('frames') - f0
    bss = e.sym['__bss_end']
    ram = []
    for a in range(bss, 0x1000, 128): ram += e.c("READ_MEM SRAM %d %d" % (a, min(128, 0x1000 - a)))['values']
    free = next((i for i, v in enumerate(ram) if v != 0xA5), len(ram))  # the emulator reads only up to 0xFFF: at least this much
    print('3000 frames: builds %d (%.1f fps), most vsyncs in one build %d, plain rows %d, ring max %d, corner %d, stack never used %d bytes' % (
        b, b * 60 / 3000, e.rd('build_vs_max')[0], e.w16('plain_rows'), e.w16('buf_used_max'), e.rd('cam_cnr')[0], free))
finally:
    e.close()
