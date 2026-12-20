#pragma once
#include "source_devices.h"
#include "state_access.h"
/* DMA descriptors use logical source addresses, never a flat AVR RAM image.
 * The native transfer reads canonical SPI page $02, outside every hot range.
 * A caller-owned buffer remains private across explicit source-NMI service.
 */
#define SPY_BANKED_DMA_SOURCE_BASE 0
#define SPY_BANKED_DMA_BYTES 16
#ifndef SPY_BANKED_DMA_BUFFER
#define SPY_BANKED_DMA_BUFFER spy_banked_dma_buffer
#endif
