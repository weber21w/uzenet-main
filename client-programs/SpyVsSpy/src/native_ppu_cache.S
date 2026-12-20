/* Write-through native PPU-address cache. Canonical SPI bytes remain current,
 * so snapshots/rollback need no hidden state. Cache reads avoid two external
 * transactions per PPUDATA write. State loads invalidate host/snapshot inputs.
 */
#include "ppu_config.h"
#define __wrap_SpiRamReadU8 spy_native_source_read
#include "mode13_ppu.S"
#undef __wrap_SpiRamReadU8
.section .bss
.global spy_native_address_valid
spy_native_address_valid: .skip 1
.Laddress_low: .skip 1
.Laddress_high: .skip 1
.section .text.__wrap_SpiRamReadU8,"ax",@progbits
.global __wrap_SpiRamReadU8
__wrap_SpiRamReadU8:
    cpi r24,1
    brne .Lsource
    cpi r23,hi8(SPY_PPU_REGISTERS)
    brne .Lsource
    cpi r22,lo8(SPY_PPU_REGISTERS+PPU_ADDRESS_LO)
    breq .Llow
    cpi r22,lo8(SPY_PPU_REGISTERS+PPU_ADDRESS_HI)
    brne .Lsource
    lds r25,spy_native_address_valid
    sbrs r25,1
    rjmp .Lread_high
    lds r24,.Laddress_high
    clr r25
    ret
.Lread_high:
    call __real_SpiRamReadU8
    sts .Laddress_high,r24
    lds r25,spy_native_address_valid
    ori r25,2
    rjmp .Lvalid
.Llow:
    lds r25,spy_native_address_valid
    sbrs r25,0
    rjmp .Lread_low
    lds r24,.Laddress_low
    clr r25
    ret
.Lread_low:
    call __real_SpiRamReadU8
    sts .Laddress_low,r24
    lds r25,spy_native_address_valid
    ori r25,1
.Lvalid:
    sts spy_native_address_valid,r25
    clr r25
    ret
.Lsource:
    jmp spy_native_source_read
.section .text.__wrap_SpiRamWriteU8,"ax",@progbits
.global __wrap_SpiRamWriteU8
__wrap_SpiRamWriteU8:
    cpi r24,1
    brne .Lwrite
    cpi r23,hi8(SPY_PPU_REGISTERS)
    brne .Lwrite
    cpi r22,lo8(SPY_PPU_REGISTERS+PPU_ADDRESS_LO)
    breq .Lwrite_low
    cpi r22,lo8(SPY_PPU_REGISTERS+PPU_ADDRESS_HI)
    brne .Lwrite
    sts .Laddress_high,r20
    lds r25,spy_native_address_valid
    ori r25,2
    rjmp .Lwrite_valid
.Lwrite_low:
    sts .Laddress_low,r20
    lds r25,spy_native_address_valid
    ori r25,1
.Lwrite_valid:
    sts spy_native_address_valid,r25
.Lwrite:
    jmp spy_native_dirty_write
