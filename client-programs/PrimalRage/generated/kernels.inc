walk_kernel_0:
ldi ZH,hi8(walk_palette)
ldi r21,78
walk_pixel_pair:
mov ZL,r10
swap ZL
andi ZL,15
ld r16,Z
out VIDEO_PORT,r16
nop
nop
mov ZL,r10
andi ZL,15
ld r16,Z
out _SFR_IO_ADDR(SPDR),r2
dec r21
out VIDEO_PORT,r16
in r10,_SFR_IO_ADDR(SPDR)
brne walk_pixel_pair
mov ZL,r10
swap ZL
andi ZL,15
ori ZL,0
ld r16,Z
out VIDEO_PORT,r16
nop
nop
nop
mov ZL,r10
andi ZL,15
ori ZL,0
ld r16,Z
out VIDEO_PORT,r16
in r10,_SFR_IO_ADDR(SPDR)
nop
mov ZL,r10
swap ZL
andi ZL,15
ori ZL,0
ld r16,Z
out VIDEO_PORT,r16
nop
nop
nop
mov ZL,r10
andi ZL,15
ori ZL,0
ld r16,Z
out VIDEO_PORT,r16
nop
nop
jmp walk_end
