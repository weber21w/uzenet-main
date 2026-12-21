/* Four-channel 2A03-style mixer; fixed-delta samples borrow the noise slot. */
#include "audio/2a03_inline.s"
#if GAUNTLET_WRAP_RENDERER
#include "audio/2a03_wrapped.generated.s"
#endif
#if GAUNTLET_WRAP_PROBE
#include "audio/2a03_wrap_probe.generated.s"
#endif
#if GAUNTLET_PREFETCH_PROBE || GAUNTLET_BUFFERED_RASTER
#include "audio/2a03_prefetch.generated.s"
#endif
