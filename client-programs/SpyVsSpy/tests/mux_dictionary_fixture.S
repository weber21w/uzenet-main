/* Same cold SPI startup/allocation; both call slots select the dictionary. */
#define spy_mux_foreground spy_mux_dictionary
#define spy_mux_background_row spy_mux_dictionary
#include "mux_foreground_fixture.S"
