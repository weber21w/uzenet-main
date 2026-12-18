/* Reuse the tested cold phase allocation/startup. Mode0 builds a full native
 * shared plan; mode1 calls the dictionary alone for malformed/boundary probes.
 * The included mode2 BG-capture path is unused in this fixture.
 */
#define spy_mux_foreground spy_mux_native_field
#define spy_mux_background_row spy_mux_dictionary
#include "mux_foreground_fixture.S"
