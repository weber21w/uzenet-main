/* Run the real legacy/custom bridge regressions with RTC hooks enabled. */
#define CONFIG_UN_RUNTIME_TRACE 1
#define UART_INT_ENA(port) ((port)+0x200)
#define UART_INT_RAW(port) ((port)+0x300)
#include "test_boot_bridge.c"
