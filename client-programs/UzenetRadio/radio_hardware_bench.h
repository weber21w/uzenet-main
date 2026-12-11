#ifndef RADIO_HARDWARE_BENCH_H
#define RADIO_HARDWARE_BENCH_H
#if RADIO_HARDWARE_BENCH == 4
#include "radio_ram_bench.h"
#endif
/* Deliberately offline: same video/mixer/controller assembly, fixed PCM ring.
 * No network reset, UART traffic, SD operations, or scratch GPIO markers. */
static void radio_hardware_bench(void) __attribute__((noreturn));
static void radio_hardware_bench(void)
{
    UCSR0B &= (uint8_t)~(_BV(RXEN0)|_BV(TXEN0));
#if RADIO_HARDWARE_BENCH == 4
    radio_ram_bench();
#endif
    ClearVram();
    ui_ink=0u;
    for(uint8_t y=0u;y<RADIO_UI_HEIGHT;++y)
        Print(0u,y,PSTR("0123456789ABCDEFGHIJKLMNOPQRSTUV"));
    Print(1u,2u,PSTR("RADIO OFFLINE TIMING BENCH"));
#if RADIO_HARDWARE_BENCH == 1
    Print(1u,4u,PSTR("SILENCE: UNSIGNED 0X80"));
#elif RADIO_HARDWARE_BENCH == 2
    Print(1u,4u,PSTR("LOW: 64 64 192 192"));
#elif RADIO_HARDWARE_BENCH == 3
    Print(1u,4u,PSTR("HIGH: 64 192 64 192"));
#else
    Print(1u,4u,radio_ram_errors?PSTR("SPI RAM VERIFY FAILED"):PSTR("SPI RAM VERIFY PASSED"));
#endif
    Print(1u,6u,PSTR("NO NETWORK OR STORAGE ACCESS"));
    Print(1u,17u,PSTR("MOVE MOUSE OR EITHER DPAD"));
    Print(1u,19u,PSTR("RESET TO LEAVE BENCH ROM"));
    /* Begin over the cached midpoint, spanning four compositor tiles. */
    pointer_x=14u;pointer_y=8u;
    mouse_cell_accum_x=mouse_cell_accum_y=1;
    pointer_enabled=1u;
    ui_pointer_show();
    for(;;){
        WaitVsync(1u);
        (void)radio_input_buttons();
    }
}
#endif
