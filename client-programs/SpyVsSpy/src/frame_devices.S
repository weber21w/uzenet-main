/* Native frame presentation reads canonical source OAM directly. The original
 * page2/OAMADDR0 DMA therefore needs no SPI-to-SPI shadow copy. Other validated
 * device operations retain the established native adapter.
 */
#define spy_action_io_write spy_frame_device_write
#include "../data/native/banked-devices/dispatch.S"
#undef spy_action_io_write
.section .text.spy_action_io_write,"ax",@progbits
.global spy_action_io_write
spy_action_io_write:
    cpi r23,0x40
    brne .Ldevice_write
    cpi r22,0x14
    brne .Ldevice_write
    cpi r20,2
    brne .Ldevice_write
    lds r25,SPY_DEVICE_CONTEXT+SPY_DEVICE_OAMADDR
    tst r25
    brne .Ldevice_write
    ret
.Ldevice_write:
    jmp spy_frame_device_write
