#pragma once
/* Caller-owned result byte for the register-preserving virtual NMI entry.
 * The scheduler must supply source time and own the SPI bus before entry.
 * This is a callable service, not an AVR interrupt vector or source clock.
 */
#ifndef SPY_NMI_STATUS
#define SPY_NMI_STATUS spy_nmi_status
#endif
