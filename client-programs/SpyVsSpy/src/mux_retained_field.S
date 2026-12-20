/* Reuse the tested MFGS compactor and shared/streaming planner instructions,
 * replacing source recomposition by reads from the native retained image.
 * Same ABI/status as spy_mux_complete_field; blanked, stable, owned SPI.
 * The reused FG entry snapshots canonical source OAM into its phase window;
 * callers keep it consistent with the retained image. Plans, cache refills,
 * palettes and publication retain the preceding native producer format.
 * This still rebuilds a complete cache plan, not a gameplay-time deadline.
 */
#define spy_mux_foreground spy_mux_retained_foreground
#define spy_mux_foreground_publish spy_mux_retained_foreground_publish
#define spy_sparse_oam_line spy_sparse_retained_packet
#include "mux_foreground.S"
#undef spy_sparse_oam_line
#define spy_mux_native_field spy_mux_retained_shared
#define spy_mux_native_field_publish spy_mux_retained_shared_publish
#define spy_mux_background_row spy_mux_retained_background_row
#include "mux_native_field.S"
#define spy_mux_complete_field spy_mux_retained_field
#define spy_mux_complete_field_publish spy_mux_retained_field_publish
#include "mux_complete_field.S"
