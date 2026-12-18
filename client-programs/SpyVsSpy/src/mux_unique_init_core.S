/* The native initializer's only U8 reads are its preload target lengths.
 * The source payload read hook uses that initializer's stable row registerr2
 * to select the original offset after duplicate payloads have been skipped.
 */
#define spy_mux_stream_init spy_mux_unique_init_core
#define spy_mux_stream_init_publish spy_mux_unique_init_core_publish
#define SpiRamReadU8 spy_mux_unique_target_length
#define SpiRamReadInto spy_mux_unique_prefill_read
#include "mux_stream_init.S"
