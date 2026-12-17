/*
 * Separate assembly unit for the generated 10.2 KiB HGR codelet tables.
 *
 * Keeping this out of uzeboxVideoEngineCore.s is intentional: that kernel
 * translation unit uses RCALL to hsync_pulse. Textually inserting the large
 * codelet block before hsync_pulse would exceed AVR's +/-2048-word RCALL range.
 */
#include <avr/io.h>
#include "defines.h"
#include "a2hgr_codelets.inc"
