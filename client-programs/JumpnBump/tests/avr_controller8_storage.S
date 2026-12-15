.section .bss.controller_cache,"aw",@nobits
.global controller_cache,joypad1_status_lo,joypad2_status_lo,joypad1_status_hi,joypad2_status_hi,joypadsConnectionStatus
controller_cache:
 .space 3
joypad1_status_lo:
 .space 2
joypad1_status_hi:
 .space 2
 .space 6
joypad2_status_lo:
 .space 2
joypad2_status_hi:
 .space 2
 .space 7
joypadsConnectionStatus:
 .space 1
