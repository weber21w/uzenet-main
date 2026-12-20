/* Run the resident native PPU-update routine on actual emulated SPI RAM.
 * Host supplies canonical source RAM and rendering input caches at a stop,
 * never injected native outputs. Match the title's shared scratch addresses. */
#include <avr/io.h>
.global spy_oam,spy_line_admission,spy_sd_context,spy_sd_buffer
.set spy_oam,0xd1c
.set spy_line_admission,0xe34
.set spy_sd_context,spy_line_admission
.set spy_sd_buffer,0x100
.section .bss
.global ppu_status,ppu_selected
ppu_status: .skip 1
ppu_selected: .skip 1
#ifdef SPY_PPU_CACHE_FIXTURE
.global attr_operation,attr_address,attr_length,attr_value,attr_bank,spy_m13_bg_dirty
attr_operation: .skip 1
attr_address: .skip 2
attr_length: .skip 2
attr_value: .skip 1
attr_bank: .skip 1
spy_m13_bg_dirty: .skip 1
#endif
.section .text.main,"ax",@progbits
.global main,ppu_run,ppu_returned,ppu_done,ppu_failed
main:
    cli
    call spy_sd_init
    tst r24
    brne ppu_failed
    call spy_ram_init
    cpi r24,2
    brlo ppu_failed
ppu_run:
#ifdef SPY_PPU_CACHE_FIXTURE
    lds r24,attr_operation
    tst r24
    breq .Lattr_update
    lds r22,attr_address
    lds r23,attr_address+1
    cpi r24,1
    lds r24,attr_bank
    brne .Lattr_bulk
    lds r20,attr_value
    call SpiRamWriteU8
    rjmp ppu_done
.Lattr_bulk:
    ldi r20,lo8(0x200)
    ldi r21,hi8(0x200)
    lds r18,attr_length
    lds r19,attr_length+1
    call SpiRamWriteFrom
    rjmp ppu_done
.Lattr_update:
#endif
    call spy_state_load
    ldi r24,lo8(spy_oam)
    ldi r25,hi8(spy_oam)
    call spy_ppu_tick_930c
ppu_returned:
    sts ppu_selected,r24
    call spy_state_commit
    ldi r24,1
    sts ppu_status,r24
ppu_done:
    rjmp ppu_run
ppu_failed:
    ldi r24,255
    sts ppu_status,r24
    rjmp ppu_failed
#ifdef SPY_PPU_CACHE_FIXTURE
.global __wrap_SpiRamReadU8
__wrap_SpiRamReadU8:
    jmp __real_SpiRamReadU8
#endif
