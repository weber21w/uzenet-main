#include <avr/io.h>
.text
.global pair_12
.type pair_12,@function
pair_12:
out _SFR_IO_ADDR(SPDR),r24
.rept 11
nop
.endr
out _SFR_IO_ADDR(SPDR),r22
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size pair_12,.-pair_12
.global read_12
.type read_12,@function
read_12:
out _SFR_IO_ADDR(SPDR),r24
.rept 11
nop
.endr
in r24,_SFR_IO_ADDR(SPDR)
mov r20,r24
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r20
ret
.size read_12,.-read_12
.global hold_12
.type hold_12,@function
hold_12:
out _SFR_IO_ADDR(SPDR),r24
.rept 9
nop
.endr
sbi _SFR_IO_ADDR(PORTA),4
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size hold_12,.-hold_12
.global write_12
.type write_12,@function
write_12:
movw r30,r24
ld r18,Z+
.Lwrite_12:
out _SFR_IO_ADDR(SPDR),r18
ld r18,Z+
.rept 5
nop
.endr
subi r22,1
sbci r23,0
brne .Lwrite_12
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size write_12,.-write_12
.global pair_13
.type pair_13,@function
pair_13:
out _SFR_IO_ADDR(SPDR),r24
.rept 12
nop
.endr
out _SFR_IO_ADDR(SPDR),r22
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size pair_13,.-pair_13
.global read_13
.type read_13,@function
read_13:
out _SFR_IO_ADDR(SPDR),r24
.rept 12
nop
.endr
in r24,_SFR_IO_ADDR(SPDR)
mov r20,r24
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r20
ret
.size read_13,.-read_13
.global hold_13
.type hold_13,@function
hold_13:
out _SFR_IO_ADDR(SPDR),r24
.rept 10
nop
.endr
sbi _SFR_IO_ADDR(PORTA),4
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size hold_13,.-hold_13
.global write_13
.type write_13,@function
write_13:
movw r30,r24
ld r18,Z+
.Lwrite_13:
out _SFR_IO_ADDR(SPDR),r18
ld r18,Z+
.rept 6
nop
.endr
subi r22,1
sbci r23,0
brne .Lwrite_13
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size write_13,.-write_13
.global pair_14
.type pair_14,@function
pair_14:
out _SFR_IO_ADDR(SPDR),r24
.rept 13
nop
.endr
out _SFR_IO_ADDR(SPDR),r22
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size pair_14,.-pair_14
.global read_14
.type read_14,@function
read_14:
out _SFR_IO_ADDR(SPDR),r24
.rept 13
nop
.endr
in r24,_SFR_IO_ADDR(SPDR)
mov r20,r24
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r20
ret
.size read_14,.-read_14
.global hold_14
.type hold_14,@function
hold_14:
out _SFR_IO_ADDR(SPDR),r24
.rept 11
nop
.endr
sbi _SFR_IO_ADDR(PORTA),4
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size hold_14,.-hold_14
.global write_14
.type write_14,@function
write_14:
movw r30,r24
ld r18,Z+
.Lwrite_14:
out _SFR_IO_ADDR(SPDR),r18
ld r18,Z+
.rept 7
nop
.endr
subi r22,1
sbci r23,0
brne .Lwrite_14
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size write_14,.-write_14
.global pair_15
.type pair_15,@function
pair_15:
out _SFR_IO_ADDR(SPDR),r24
.rept 14
nop
.endr
out _SFR_IO_ADDR(SPDR),r22
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size pair_15,.-pair_15
.global read_15
.type read_15,@function
read_15:
out _SFR_IO_ADDR(SPDR),r24
.rept 14
nop
.endr
in r24,_SFR_IO_ADDR(SPDR)
mov r20,r24
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r20
ret
.size read_15,.-read_15
.global hold_15
.type hold_15,@function
hold_15:
out _SFR_IO_ADDR(SPDR),r24
.rept 12
nop
.endr
sbi _SFR_IO_ADDR(PORTA),4
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size hold_15,.-hold_15
.global write_15
.type write_15,@function
write_15:
movw r30,r24
ld r18,Z+
.Lwrite_15:
out _SFR_IO_ADDR(SPDR),r18
ld r18,Z+
.rept 8
nop
.endr
subi r22,1
sbci r23,0
brne .Lwrite_15
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size write_15,.-write_15
.global rstream_15_16
.type rstream_15_16,@function
rstream_15_16:
movw r30,r24
ldi r18,255
clr r20
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
st Z,r20
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size rstream_15_16,.-rstream_15_16
.global rstream_15_17
.type rstream_15_17,@function
rstream_15_17:
movw r30,r24
ldi r18,255
clr r20
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
st Z,r20
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size rstream_15_17,.-rstream_15_17
.global rstream_15_18
.type rstream_15_18,@function
rstream_15_18:
movw r30,r24
ldi r18,255
clr r20
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
st Z,r20
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size rstream_15_18,.-rstream_15_18
.global rstream_15_19
.type rstream_15_19,@function
rstream_15_19:
movw r30,r24
ldi r18,255
clr r20
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
st Z,r20
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size rstream_15_19,.-rstream_15_19
.global rstream_15_20
.type rstream_15_20,@function
rstream_15_20:
movw r30,r24
ldi r18,255
clr r20
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 4
nop
.endr
st Z,r20
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size rstream_15_20,.-rstream_15_20
.global rstream_15_24
.type rstream_15_24,@function
rstream_15_24:
movw r30,r24
ldi r18,255
clr r20
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 12
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 8
nop
.endr
st Z,r20
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size rstream_15_24,.-rstream_15_24
.global pair_16
.type pair_16,@function
pair_16:
out _SFR_IO_ADDR(SPDR),r24
.rept 15
nop
.endr
out _SFR_IO_ADDR(SPDR),r22
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size pair_16,.-pair_16
.global read_16
.type read_16,@function
read_16:
out _SFR_IO_ADDR(SPDR),r24
.rept 15
nop
.endr
in r24,_SFR_IO_ADDR(SPDR)
mov r20,r24
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r20
ret
.size read_16,.-read_16
.global hold_16
.type hold_16,@function
hold_16:
out _SFR_IO_ADDR(SPDR),r24
.rept 13
nop
.endr
sbi _SFR_IO_ADDR(PORTA),4
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size hold_16,.-hold_16
.global write_16
.type write_16,@function
write_16:
movw r30,r24
ld r18,Z+
.Lwrite_16:
out _SFR_IO_ADDR(SPDR),r18
ld r18,Z+
.rept 9
nop
.endr
subi r22,1
sbci r23,0
brne .Lwrite_16
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size write_16,.-write_16
.global rstream_16_17
.type rstream_16_17,@function
rstream_16_17:
movw r30,r24
ldi r18,255
clr r20
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
st Z,r20
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size rstream_16_17,.-rstream_16_17
.global rstream_16_18
.type rstream_16_18,@function
rstream_16_18:
movw r30,r24
ldi r18,255
clr r20
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
st Z,r20
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size rstream_16_18,.-rstream_16_18
.global rstream_16_19
.type rstream_16_19,@function
rstream_16_19:
movw r30,r24
ldi r18,255
clr r20
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
st Z,r20
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size rstream_16_19,.-rstream_16_19
.global rstream_16_20
.type rstream_16_20,@function
rstream_16_20:
movw r30,r24
ldi r18,255
clr r20
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 3
nop
.endr
st Z,r20
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size rstream_16_20,.-rstream_16_20
.global rstream_16_24
.type rstream_16_24,@function
rstream_16_24:
movw r30,r24
ldi r18,255
clr r20
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 13
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 7
nop
.endr
st Z,r20
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size rstream_16_24,.-rstream_16_24
.global pair_17
.type pair_17,@function
pair_17:
out _SFR_IO_ADDR(SPDR),r24
.rept 16
nop
.endr
out _SFR_IO_ADDR(SPDR),r22
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size pair_17,.-pair_17
.global read_17
.type read_17,@function
read_17:
out _SFR_IO_ADDR(SPDR),r24
.rept 16
nop
.endr
in r24,_SFR_IO_ADDR(SPDR)
mov r20,r24
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r20
ret
.size read_17,.-read_17
.global hold_17
.type hold_17,@function
hold_17:
out _SFR_IO_ADDR(SPDR),r24
.rept 14
nop
.endr
sbi _SFR_IO_ADDR(PORTA),4
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size hold_17,.-hold_17
.global write_17
.type write_17,@function
write_17:
movw r30,r24
ld r18,Z+
.Lwrite_17:
out _SFR_IO_ADDR(SPDR),r18
ld r18,Z+
.rept 10
nop
.endr
subi r22,1
sbci r23,0
brne .Lwrite_17
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size write_17,.-write_17
.global rstream_17_18
.type rstream_17_18,@function
rstream_17_18:
movw r30,r24
ldi r18,255
clr r20
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
st Z,r20
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size rstream_17_18,.-rstream_17_18
.global rstream_17_19
.type rstream_17_19,@function
rstream_17_19:
movw r30,r24
ldi r18,255
clr r20
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
st Z,r20
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size rstream_17_19,.-rstream_17_19
.global rstream_17_20
.type rstream_17_20,@function
rstream_17_20:
movw r30,r24
ldi r18,255
clr r20
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 2
nop
.endr
st Z,r20
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size rstream_17_20,.-rstream_17_20
.global rstream_17_24
.type rstream_17_24,@function
rstream_17_24:
movw r30,r24
ldi r18,255
clr r20
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 14
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 6
nop
.endr
st Z,r20
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size rstream_17_24,.-rstream_17_24
.global pair_18
.type pair_18,@function
pair_18:
out _SFR_IO_ADDR(SPDR),r24
.rept 17
nop
.endr
out _SFR_IO_ADDR(SPDR),r22
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size pair_18,.-pair_18
.global read_18
.type read_18,@function
read_18:
out _SFR_IO_ADDR(SPDR),r24
.rept 17
nop
.endr
in r24,_SFR_IO_ADDR(SPDR)
mov r20,r24
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r20
ret
.size read_18,.-read_18
.global hold_18
.type hold_18,@function
hold_18:
out _SFR_IO_ADDR(SPDR),r24
.rept 15
nop
.endr
sbi _SFR_IO_ADDR(PORTA),4
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size hold_18,.-hold_18
.global write_18
.type write_18,@function
write_18:
movw r30,r24
ld r18,Z+
.Lwrite_18:
out _SFR_IO_ADDR(SPDR),r18
ld r18,Z+
.rept 11
nop
.endr
subi r22,1
sbci r23,0
brne .Lwrite_18
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size write_18,.-write_18
.global rstream_18_19
.type rstream_18_19,@function
rstream_18_19:
movw r30,r24
ldi r18,255
clr r20
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 0
nop
.endr
st Z,r20
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size rstream_18_19,.-rstream_18_19
.global rstream_18_20
.type rstream_18_20,@function
rstream_18_20:
movw r30,r24
ldi r18,255
clr r20
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 1
nop
.endr
st Z,r20
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size rstream_18_20,.-rstream_18_20
.global rstream_18_24
.type rstream_18_24,@function
rstream_18_24:
movw r30,r24
ldi r18,255
clr r20
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
out _SFR_IO_ADDR(SPDR),r18
st Z+,r20
.rept 15
nop
.endr
in r20,_SFR_IO_ADDR(SPDR)
.rept 5
nop
.endr
st Z,r20
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size rstream_18_24,.-rstream_18_24
.global pair_19
.type pair_19,@function
pair_19:
out _SFR_IO_ADDR(SPDR),r24
.rept 18
nop
.endr
out _SFR_IO_ADDR(SPDR),r22
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size pair_19,.-pair_19
.global read_19
.type read_19,@function
read_19:
out _SFR_IO_ADDR(SPDR),r24
.rept 18
nop
.endr
in r24,_SFR_IO_ADDR(SPDR)
mov r20,r24
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r20
ret
.size read_19,.-read_19
.global hold_19
.type hold_19,@function
hold_19:
out _SFR_IO_ADDR(SPDR),r24
.rept 16
nop
.endr
sbi _SFR_IO_ADDR(PORTA),4
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size hold_19,.-hold_19
.global write_19
.type write_19,@function
write_19:
movw r30,r24
ld r18,Z+
.Lwrite_19:
out _SFR_IO_ADDR(SPDR),r18
ld r18,Z+
.rept 12
nop
.endr
subi r22,1
sbci r23,0
brne .Lwrite_19
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size write_19,.-write_19
.global pair_20
.type pair_20,@function
pair_20:
out _SFR_IO_ADDR(SPDR),r24
.rept 19
nop
.endr
out _SFR_IO_ADDR(SPDR),r22
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size pair_20,.-pair_20
.global read_20
.type read_20,@function
read_20:
out _SFR_IO_ADDR(SPDR),r24
.rept 19
nop
.endr
in r24,_SFR_IO_ADDR(SPDR)
mov r20,r24
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r20
ret
.size read_20,.-read_20
.global hold_20
.type hold_20,@function
hold_20:
out _SFR_IO_ADDR(SPDR),r24
.rept 17
nop
.endr
sbi _SFR_IO_ADDR(PORTA),4
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size hold_20,.-hold_20
.global write_20
.type write_20,@function
write_20:
movw r30,r24
ld r18,Z+
.Lwrite_20:
out _SFR_IO_ADDR(SPDR),r18
ld r18,Z+
.rept 13
nop
.endr
subi r22,1
sbci r23,0
brne .Lwrite_20
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size write_20,.-write_20
.global pair_21
.type pair_21,@function
pair_21:
out _SFR_IO_ADDR(SPDR),r24
.rept 20
nop
.endr
out _SFR_IO_ADDR(SPDR),r22
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size pair_21,.-pair_21
.global read_21
.type read_21,@function
read_21:
out _SFR_IO_ADDR(SPDR),r24
.rept 20
nop
.endr
in r24,_SFR_IO_ADDR(SPDR)
mov r20,r24
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r20
ret
.size read_21,.-read_21
.global hold_21
.type hold_21,@function
hold_21:
out _SFR_IO_ADDR(SPDR),r24
.rept 18
nop
.endr
sbi _SFR_IO_ADDR(PORTA),4
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size hold_21,.-hold_21
.global write_21
.type write_21,@function
write_21:
movw r30,r24
ld r18,Z+
.Lwrite_21:
out _SFR_IO_ADDR(SPDR),r18
ld r18,Z+
.rept 14
nop
.endr
subi r22,1
sbci r23,0
brne .Lwrite_21
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size write_21,.-write_21
.global pair_22
.type pair_22,@function
pair_22:
out _SFR_IO_ADDR(SPDR),r24
.rept 21
nop
.endr
out _SFR_IO_ADDR(SPDR),r22
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size pair_22,.-pair_22
.global read_22
.type read_22,@function
read_22:
out _SFR_IO_ADDR(SPDR),r24
.rept 21
nop
.endr
in r24,_SFR_IO_ADDR(SPDR)
mov r20,r24
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r20
ret
.size read_22,.-read_22
.global hold_22
.type hold_22,@function
hold_22:
out _SFR_IO_ADDR(SPDR),r24
.rept 19
nop
.endr
sbi _SFR_IO_ADDR(PORTA),4
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size hold_22,.-hold_22
.global write_22
.type write_22,@function
write_22:
movw r30,r24
ld r18,Z+
.Lwrite_22:
out _SFR_IO_ADDR(SPDR),r18
ld r18,Z+
.rept 15
nop
.endr
subi r22,1
sbci r23,0
brne .Lwrite_22
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size write_22,.-write_22
.global pair_23
.type pair_23,@function
pair_23:
out _SFR_IO_ADDR(SPDR),r24
.rept 22
nop
.endr
out _SFR_IO_ADDR(SPDR),r22
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size pair_23,.-pair_23
.global read_23
.type read_23,@function
read_23:
out _SFR_IO_ADDR(SPDR),r24
.rept 22
nop
.endr
in r24,_SFR_IO_ADDR(SPDR)
mov r20,r24
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r20
ret
.size read_23,.-read_23
.global hold_23
.type hold_23,@function
hold_23:
out _SFR_IO_ADDR(SPDR),r24
.rept 20
nop
.endr
sbi _SFR_IO_ADDR(PORTA),4
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size hold_23,.-hold_23
.global write_23
.type write_23,@function
write_23:
movw r30,r24
ld r18,Z+
.Lwrite_23:
out _SFR_IO_ADDR(SPDR),r18
ld r18,Z+
.rept 16
nop
.endr
subi r22,1
sbci r23,0
brne .Lwrite_23
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size write_23,.-write_23
.global pair_24
.type pair_24,@function
pair_24:
out _SFR_IO_ADDR(SPDR),r24
.rept 23
nop
.endr
out _SFR_IO_ADDR(SPDR),r22
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size pair_24,.-pair_24
.global read_24
.type read_24,@function
read_24:
out _SFR_IO_ADDR(SPDR),r24
.rept 23
nop
.endr
in r24,_SFR_IO_ADDR(SPDR)
mov r20,r24
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r20
ret
.size read_24,.-read_24
.global hold_24
.type hold_24,@function
hold_24:
out _SFR_IO_ADDR(SPDR),r24
.rept 21
nop
.endr
sbi _SFR_IO_ADDR(PORTA),4
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size hold_24,.-hold_24
.global write_24
.type write_24,@function
write_24:
movw r30,r24
ld r18,Z+
.Lwrite_24:
out _SFR_IO_ADDR(SPDR),r18
ld r18,Z+
.rept 17
nop
.endr
subi r22,1
sbci r23,0
brne .Lwrite_24
.rept 32
nop
.endr
in r25,_SFR_IO_ADDR(SPSR)
in r18,_SFR_IO_ADDR(SPDR)
mov r24,r18
ret
.size write_24,.-write_24
