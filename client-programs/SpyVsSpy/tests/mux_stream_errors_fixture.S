/* Mode0 initializes; mode1 steps row held in mux_prepare_control. */
#define spy_mux_foreground spy_mux_stream_init
#define spy_mux_background_row spy_mux_stream_row
#include "mux_foreground_fixture.S"
