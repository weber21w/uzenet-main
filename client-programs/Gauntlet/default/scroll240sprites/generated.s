/* Generated direct encoded-pixel scanout. */
.section .text
s240_bg_loop:
mov XH,ZL
ld r16,X
out VIDEO,r16
inc XL
ld r16,X
ld r18,Y+
out VIDEO,r16
inc XL
ld r16,X
cpi r18,64
nop
out VIDEO,r16
inc XL
ld r16,X
in r10,S240_SPI
out S240_SPI,r2
out VIDEO,r16
mov XL,r10
ld r16,X
movw ZL,r18
nop
out VIDEO,r16
inc XL
ld r16,X
nop
nop
out VIDEO,r16
inc XL
ld r16,X
inc XL
nop
out VIDEO,r16
ld r17,X
in XL,S240_SPI
out S240_SPI,r2
ldi XH,hi8(s240_pair_lut)
s240_pair_dispatch:
out VIDEO,r17
brcs s240_bg_loop
s240_ram_loop:
ld XL,Z+
ld r16,X+
out VIDEO,r16
ld r16,X
ldi XH,hi8(s240_pair_lut)
ld XL,Z+
out VIDEO,r16
ld r16,X+
ld r18,Y+
out S240_SPI,r2
out VIDEO,r16
ld r16,X
ldi XH,hi8(s240_pair_lut)
ld XL,Z+
out VIDEO,r16
ld r16,X+
cpi r18,64
nop
nop
out VIDEO,r16
ld r16,X
ldi XH,hi8(s240_pair_lut)
ld XL,Z+
out VIDEO,r16
ld r16,X+
ld r17,X
movw ZL,r18
out VIDEO,r16
in XL,S240_SPI
out S240_SPI,r2
ldi XH,hi8(s240_pair_lut)
rjmp s240_pair_dispatch
.global s240_head_bg_0
s240_head_bg_0:
WAIT r25,18
mov XH,r20
ld r16,X
cpi r18,64
out VIDEO,r16
inc XL
ld r16,X
nop
nop
out VIDEO,r16
inc XL
ld r16,X
nop
nop
out VIDEO,r16
inc XL
ld r16,X
in r10,S240_SPI
out S240_SPI,r2
out VIDEO,r16
mov XL,r10
ld r16,X
movw ZL,r18
nop
out VIDEO,r16
inc XL
ld r16,X
inc XL
nop
out VIDEO,r16
ld r16,X
inc XL
ld r17,X
out VIDEO,r16
in XL,S240_SPI
out S240_SPI,r2
ldi XH,hi8(s240_pair_lut)
rjmp s240_pair_dispatch
.global s240_head_bg_1
s240_head_bg_1:
WAIT r25,17
mov XH,r20
inc XL
ld r16,X
cpi r18,64
out VIDEO,r16
inc XL
ld r16,X
nop
nop
out VIDEO,r16
inc XL
ld r16,X
in r10,S240_SPI
out S240_SPI,r2
out VIDEO,r16
mov XL,r10
ld r16,X
movw ZL,r18
nop
out VIDEO,r16
inc XL
ld r16,X
inc XL
nop
out VIDEO,r16
ld r16,X
inc XL
ld r17,X
out VIDEO,r16
in XL,S240_SPI
out S240_SPI,r2
ldi XH,hi8(s240_pair_lut)
rjmp s240_pair_dispatch
.global s240_head_bg_2
s240_head_bg_2:
WAIT r25,16
mov XH,r20
inc XL
inc XL
ld r16,X
cpi r18,64
out VIDEO,r16
inc XL
ld r16,X
in r10,S240_SPI
out S240_SPI,r2
out VIDEO,r16
mov XL,r10
ld r16,X
movw ZL,r18
nop
out VIDEO,r16
inc XL
ld r16,X
inc XL
nop
out VIDEO,r16
ld r16,X
inc XL
ld r17,X
out VIDEO,r16
in XL,S240_SPI
out S240_SPI,r2
ldi XH,hi8(s240_pair_lut)
rjmp s240_pair_dispatch
.global s240_head_bg_3
s240_head_bg_3:
WAIT r25,13
mov XH,r20
inc XL
inc XL
inc XL
ld r16,X
in r10,S240_SPI
out S240_SPI,r2
cpi r18,64
out VIDEO,r16
mov XL,r10
ld r16,X
movw ZL,r18
nop
out VIDEO,r16
inc XL
ld r16,X
inc XL
nop
out VIDEO,r16
ld r16,X
inc XL
ld r17,X
out VIDEO,r16
in XL,S240_SPI
out S240_SPI,r2
ldi XH,hi8(s240_pair_lut)
rjmp s240_pair_dispatch
.global s240_head_bg_4
s240_head_bg_4:
WAIT r25,17
mov XH,r20
ld r16,X
movw ZL,r18
cpi r18,64
out VIDEO,r16
inc XL
ld r16,X
inc XL
nop
out VIDEO,r16
ld r16,X
inc XL
ld r17,X
out VIDEO,r16
in XL,S240_SPI
out S240_SPI,r2
ldi XH,hi8(s240_pair_lut)
rjmp s240_pair_dispatch
.global s240_head_bg_5
s240_head_bg_5:
WAIT r25,15
mov XH,r20
inc XL
ld r16,X
movw ZL,r18
inc XL
cpi r18,64
out VIDEO,r16
ld r16,X
inc XL
ld r17,X
out VIDEO,r16
in XL,S240_SPI
out S240_SPI,r2
ldi XH,hi8(s240_pair_lut)
rjmp s240_pair_dispatch
.global s240_head_bg_6
s240_head_bg_6:
WAIT r25,12
mov XH,r20
inc XL
inc XL
ld r16,X
movw ZL,r18
inc XL
ld r17,X
cpi r18,64
out VIDEO,r16
in XL,S240_SPI
out S240_SPI,r2
ldi XH,hi8(s240_pair_lut)
rjmp s240_pair_dispatch
.global s240_head_bg_7
s240_head_bg_7:
WAIT r25,8
mov XH,r20
inc XL
inc XL
inc XL
ld r16,X
movw ZL,r18
mov r17,r16
in XL,S240_SPI
out S240_SPI,r2
ldi XH,hi8(s240_pair_lut)
cpi r18,64
rjmp s240_pair_dispatch
.global s240_head_ram_0
s240_head_ram_0:
WAIT r25,13
mov ZL,r20
mov ZH,r19
subi ZL,lo8(-0)
ld XL,Z+
ldi XH,hi8(s240_pair_lut)
ld r16,X+
cpi r18,64
out VIDEO,r16
ld r16,X
ldi XH,hi8(s240_pair_lut)
ld XL,Z+
out VIDEO,r16
ld r16,X+
out S240_SPI,r2
nop
nop
out VIDEO,r16
ld r16,X
ldi XH,hi8(s240_pair_lut)
ld XL,Z+
out VIDEO,r16
ld r16,X+
nop
nop
nop
out VIDEO,r16
ld r16,X
ldi XH,hi8(s240_pair_lut)
ld XL,Z+
out VIDEO,r16
ld r16,X+
ld r17,X
movw ZL,r18
out VIDEO,r16
in XL,S240_SPI
out S240_SPI,r2
ldi XH,hi8(s240_pair_lut)
rjmp s240_pair_dispatch
.global s240_head_ram_1
s240_head_ram_1:
WAIT r25,8
mov ZL,r20
mov ZH,r19
subi ZL,lo8(-0)
ld XL,Z+
ldi XH,hi8(s240_pair_lut)
ld r16,X+
ld r16,X
ldi XH,hi8(s240_pair_lut)
ld XL,Z+
cpi r18,64
out VIDEO,r16
ld r16,X+
out S240_SPI,r2
nop
nop
out VIDEO,r16
ld r16,X
ldi XH,hi8(s240_pair_lut)
ld XL,Z+
out VIDEO,r16
ld r16,X+
nop
nop
nop
out VIDEO,r16
ld r16,X
ldi XH,hi8(s240_pair_lut)
ld XL,Z+
out VIDEO,r16
ld r16,X+
ld r17,X
movw ZL,r18
out VIDEO,r16
in XL,S240_SPI
out S240_SPI,r2
ldi XH,hi8(s240_pair_lut)
rjmp s240_pair_dispatch
.global s240_head_ram_2
s240_head_ram_2:
WAIT r25,12
mov ZL,r20
mov ZH,r19
subi ZL,lo8(-1)
ld XL,Z+
ldi XH,hi8(s240_pair_lut)
ld r16,X+
out S240_SPI,r2
cpi r18,64
out VIDEO,r16
ld r16,X
ldi XH,hi8(s240_pair_lut)
ld XL,Z+
out VIDEO,r16
ld r16,X+
nop
nop
nop
out VIDEO,r16
ld r16,X
ldi XH,hi8(s240_pair_lut)
ld XL,Z+
out VIDEO,r16
ld r16,X+
ld r17,X
movw ZL,r18
out VIDEO,r16
in XL,S240_SPI
out S240_SPI,r2
ldi XH,hi8(s240_pair_lut)
rjmp s240_pair_dispatch
.global s240_head_ram_3
s240_head_ram_3:
WAIT r25,7
mov ZL,r20
mov ZH,r19
subi ZL,lo8(-1)
ld XL,Z+
ldi XH,hi8(s240_pair_lut)
ld r16,X+
ld r16,X
ldi XH,hi8(s240_pair_lut)
ld XL,Z+
out S240_SPI,r2
cpi r18,64
out VIDEO,r16
ld r16,X+
nop
nop
nop
out VIDEO,r16
ld r16,X
ldi XH,hi8(s240_pair_lut)
ld XL,Z+
out VIDEO,r16
ld r16,X+
ld r17,X
movw ZL,r18
out VIDEO,r16
in XL,S240_SPI
out S240_SPI,r2
ldi XH,hi8(s240_pair_lut)
rjmp s240_pair_dispatch
.global s240_head_ram_4
s240_head_ram_4:
WAIT r25,13
mov ZL,r20
mov ZH,r19
subi ZL,lo8(-2)
ld XL,Z+
ldi XH,hi8(s240_pair_lut)
ld r16,X+
cpi r18,64
out VIDEO,r16
ld r16,X
ldi XH,hi8(s240_pair_lut)
ld XL,Z+
out VIDEO,r16
ld r16,X+
ld r17,X
movw ZL,r18
out VIDEO,r16
in XL,S240_SPI
out S240_SPI,r2
ldi XH,hi8(s240_pair_lut)
rjmp s240_pair_dispatch
.global s240_head_ram_5
s240_head_ram_5:
WAIT r25,8
mov ZL,r20
mov ZH,r19
subi ZL,lo8(-2)
ld XL,Z+
ldi XH,hi8(s240_pair_lut)
ld r16,X+
ld r16,X
ldi XH,hi8(s240_pair_lut)
ld XL,Z+
cpi r18,64
out VIDEO,r16
ld r16,X+
ld r17,X
movw ZL,r18
out VIDEO,r16
in XL,S240_SPI
out S240_SPI,r2
ldi XH,hi8(s240_pair_lut)
rjmp s240_pair_dispatch
.global s240_head_ram_6
s240_head_ram_6:
WAIT r25,10
mov ZL,r20
mov ZH,r19
subi ZL,lo8(-3)
ld XL,Z+
ldi XH,hi8(s240_pair_lut)
ld r16,X+
ld r17,X
movw ZL,r18
cpi r18,64
out VIDEO,r16
in XL,S240_SPI
out S240_SPI,r2
ldi XH,hi8(s240_pair_lut)
rjmp s240_pair_dispatch
.global s240_head_ram_7
s240_head_ram_7:
WAIT r25,4
mov ZL,r20
mov ZH,r19
subi ZL,lo8(-3)
ld XL,Z+
ldi XH,hi8(s240_pair_lut)
ld r16,X+
ld r16,X
ldi XH,hi8(s240_pair_lut)
mov r17,r16
movw ZL,r18
in XL,S240_SPI
out S240_SPI,r2
cpi r18,64
rjmp s240_pair_dispatch
.section .progmem.data.s240_codes,"a",@progbits
.global s240_head_codes
s240_head_codes:
.word pm(s240_head_bg_0),pm(s240_head_bg_1),pm(s240_head_bg_2),pm(s240_head_bg_3),pm(s240_head_bg_4),pm(s240_head_bg_5),pm(s240_head_bg_6),pm(s240_head_bg_7),pm(s240_head_ram_0),pm(s240_head_ram_1),pm(s240_head_ram_2),pm(s240_head_ram_3),pm(s240_head_ram_4),pm(s240_head_ram_5),pm(s240_head_ram_6),pm(s240_head_ram_7)
.section .text
