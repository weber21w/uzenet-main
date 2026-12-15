/* GPL-3.0-or-later. Reference is the linked C ReadControllers implementation
 * from build 53, derived from Alec Bourque's Uzebox kernel. Instructions and
 * branches are retained verbatim; SRAM and SoftReset targets are symbolic so
 * this fixture can link alongside the new reader. The runner verifies its
 * normalized instruction bytes against the retained build-53 ELF when present.
 */
#include <avr/io.h>
.section .text.StockReadControllers,"ax",@progbits
.global StockReadControllers
.type StockReadControllers,@function
StockReadControllers:
 sts joypadsConnectionStatus,r1
 sbic _SFR_IO_ADDR(PINA),0
 rjmp .Lstock_p1
 ldi r24,1
 sts joypadsConnectionStatus,r24
.Lstock_p1:
 sbic _SFR_IO_ADDR(PINA),1
 rjmp .Lstock_latch
 lds r24,joypadsConnectionStatus
 ori r24,2
 sts joypadsConnectionStatus,r24
.Lstock_latch:
 sbi _SFR_IO_ADDR(PORTA),2
 .rept 4
 lpm
 .endr
 cbi _SFR_IO_ADDR(PORTA),2
 ldi r20,16
 ldi r25,0
 ldi r24,0
 ldi r19,0
 ldi r18,0
.Lstock_bit:
 lsr r19
 ror r18
 lsr r25
 ror r24
 .rept 4
 lpm
 .endr
 cbi _SFR_IO_ADDR(PORTA),3
 sbis _SFR_IO_ADDR(PINA),0
 ori r19,128
 sbis _SFR_IO_ADDR(PINA),1
 ori r25,128
 sbi _SFR_IO_ADDR(PORTA),3
 .rept 4
 lpm
 .endr
 subi r20,1
 brne .Lstock_bit
 sts joypad1_status_lo+1,r19
 sts joypad1_status_lo,r18
 sts joypad2_status_lo+1,r25
 sts joypad2_status_lo,r24
 lds r24,joypad1_status_lo
 lds r25,joypad1_status_lo+1
 sbiw r24,15
 breq .Lstock_reset
 lds r24,joypad2_status_lo
 lds r25,joypad2_status_lo+1
 sbiw r24,15
 brne .Lstock_return
.Lstock_reset:
 call SoftReset
.Lstock_return:
 ret
.size StockReadControllers,.-StockReadControllers
