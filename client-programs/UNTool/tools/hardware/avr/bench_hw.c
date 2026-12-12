/* Preserve production reset/UART behavior. Only cancel a failed probe's
 * interactive retry prompt so a read-only automated check cannot hang. */
#define InputChooseAB BenchCancelRetry
#include "../../../esp_hw.c"
#undef InputChooseAB
u16 BenchCancelRetry(void){return BTN_B;}
