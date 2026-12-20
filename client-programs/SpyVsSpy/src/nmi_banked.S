/* Reuse the original native $8066/$92FE NMI body with its live banked ZP.
 * This is still a callable source interrupt, not a hardware ISR or clock.
 */
#include "state_access.h"
#if !SPY_BANKED_STATE
#error Banked NMI requires the canonical SPI source backend
#endif
#define SPY_RESIDENT_STATE_BASE SPY_STATE_ZP
#include "nmi.S"
