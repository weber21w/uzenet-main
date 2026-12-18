"""Packed pixels at exactly nine clocks each, including the loop boundary."""
def generate(out):
    # LPM lookup keeps both transparent-nibble cases on the same SPI cadence.
    masks=[(0xf0 if not v&0xf0 else 0)|(15 if not v&15 else 0) for v in range(256)]
    (out/'blend_masks.inc').write_text('walk_blend_masks:\n'+''.join('.byte '+','.join(map(str,masks[i:i+16]))+'\n' for i in range(0,256,16)))
    # Start the next transfer before fetching the previous receive byte.
    # SPDR's receive latch remains readable during transmission. This avoids
    # reading on the completion edge (which repeated a byte at the left edge)
    # while preserving every DAC write and the 18-cycle packed-pair cadence.
    code=['walk_kernel_0:','ldi ZH,hi8(walk_palette)','ldi r21,78',
          'walk_pixel_pair:','mov ZL,r10','swap ZL','andi ZL,15','ld r16,Z','out VIDEO_PORT,r16',
          'nop','nop','mov ZL,r10','andi ZL,15','ld r16,Z','out _SFR_IO_ADDR(SPDR),r2',
          'dec r21','out VIDEO_PORT,r16','in r10,_SFR_IO_ADDR(SPDR)',
          'brne walk_pixel_pair']
    # The untaken branch saves the cycle spent initializing the loop. Two
    # unrolled final pairs finish the real prefetch and avoid a dummy SPI read.
    for pair in (78,79):
        code+=['mov ZL,r10','swap ZL','andi ZL,15','ori ZL,0','ld r16,Z','out VIDEO_PORT,r16',
               'nop','nop','nop','mov ZL,r10','andi ZL,15','ori ZL,0','ld r16,Z','out VIDEO_PORT,r16',
               'in r10,_SFR_IO_ADDR(SPDR)' if pair==78 else 'nop','nop']
    code+=['jmp walk_end']
    (out/'kernels.inc').write_text('\n'.join(code)+'\n')
