#ifndef QBERT_MODE74_CACHE_BENCH
#define QBERT_MODE74_CACHE_BENCH
/* Component benchmark only: simulation/cache run under the real native video
 * ISR; the visible reference fixture is deliberately held fixed. */
void NativeCacheBenchInit(void);
void NativeCacheBenchStep(void);
#endif
