/* Compare idle-high TX during baud changes before changing production code. */
#define EspUartReopen BenchOriginalUartReopen
#include "../../../platform_uart.c"
#undef EspUartReopen
extern u8 bench_uart_idle_high;
void EspUartReopen(u32 baud){
 if(bench_uart_idle_high)PORTD|=_BV(PD1);
 BenchOriginalUartReopen(baud);
}
