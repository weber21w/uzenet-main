.section .mockboot,"ax",@progbits
.global MockBoot
MockBoot:
.org 2
.byte 0xb0,0x07,0x10,0xad,0x50,0x12
.org 0x1c
rjmp .Linit
.org 0x20
rjmp .Lread
.org 0x24
rjmp .Lnext
.org 0x26
rjmp .Lreset
.org 0x28
rjmp .Lroot
.org 0x2a
rjmp .Lselect
.org 0x2c
rjmp .Lcluster
.org 0x100
.Linit: jmp MockInit
.Lread: jmp MockRead
.Lnext: jmp MockNext
.Lreset: jmp MockReset
.Lroot: jmp MockRoot
.Lselect: jmp MockSelect
.Lcluster: jmp MockCluster
