#pragma once
/* One pulse/noise envelope: 3 caller-owned bytes. Register control, applied
 * length-counter halt and current length are inputs from authoritative APU
 * state, avoiding a second register/length mirror. Three voices need 9 bytes.
 */
#define SPY_ENVELOPE_START 0
#define SPY_ENVELOPE_DIVIDER 1
#define SPY_ENVELOPE_DECAY 2
#define SPY_ENVELOPE_BYTES 3
