#pragma once
#include "timed_services.h"
/* Dense release form: diagnostic PC words are omitted. Original addresses
 * remain in build metadata; all game state/clocks and instruction boundaries
 * remain authoritative. Native relocations control calls/branches.
 * NMI uses the same static helpers, with entry/exit preserving foreground
 * registers and its own SP/active context. Nested source NMI is unqualified.
 */
