#pragma once
#include "sparse_dirty.h"
#include "storage_config.h"
/* Caller-owned spy_sparse_dirty_target[3] is a little-endian SPI address.
 * The 240 little-endian 32-bit masks occupy exactly 960 bytes. Keep the output
 * disjoint from current/previous NTs, OAM, assets, raster and other live state.
 * This helper currently validates against the existing SPI allocation limit;
 * it neither reserves production history nor publishes a valid raster field.
 */
#define SPY_DIRTY_FIELD_BYTES (240*4)
#define SPY_DIRTY_FIELD_WORKSPACE_BYTES 112
