"""Apply the private CRC optimization without editing shared transport sources."""
from pathlib import Path
import sys
source=Path(sys.argv[1]).read_text()
start=source.index('.section .text.um_crc8,')
end=source.index('/* X -> body,',start)
old=source[start:end]
expected='''.section .text.um_crc8,"ax",@progbits
.Lcrc8:
 eor r24,r22
 ldi r20,8
 ldi r21,7
1: lsl r24
 brcc 2f
 eor r24,r21
2: dec r20
 brne 1b
 ret
'''
assert ''.join(old.split())==''.join(expected.split()),'Shared CRC changed; review overlay'
replacement='''/* Project CRC-8/ATM full-byte variant. Same internal contract:
 * r24 accumulator, r22 byte; only r20/r21 are clobbered, Z is restored.
 * One flash lookup replaces the shared eight-bit loop. No stack or SRAM.
 * Full 16-bit address addition permits any table alignment. */
.section .text.um_crc8,"ax",@progbits
.global JnbCrc8
.type JnbCrc8,@function
JnbCrc8:
.Lcrc8:
    eor r24,r22
    movw r20,r30
    mov r30,r24
    ldi r31,0
    subi r30,lo8(-(JnbCrcByte))
    sbci r31,hi8(-(JnbCrcByte))
    lpm r24,Z
    movw r30,r20
    ret
.size JnbCrc8,.-JnbCrc8
'''
table='''
.section .progmem.data.JnbCrcByte,"a",@progbits
JnbCrcByte:
'''
def crc(value):
    for _ in range(8):
        value=((value<<1)^(7 if value&128 else 0))&255
    return value
table+=''.join(' .byte '+','.join(str(crc(v)) for v in range(start,start+16))+'\n' for start in range(0,256,16))
# QUIT retains um_cancel, increasing the distance from retry to request's
# shared zero return. Use the upstream-supported local branch guards.
Path(sys.argv[2]).write_text('#define UN_MINIMAL_BRANCH_GUARDS 1\n'+source[:start]+replacement+source[end:]+table)
