/* Separate object: keeps the 11 KiB text codelet table away from the kernel's
 * short-range RCALL sites, exactly like a2hgr_codelets.S. */
#include <avr/io.h>
#include "defines.h"
#include "a2text_codelets.inc"
