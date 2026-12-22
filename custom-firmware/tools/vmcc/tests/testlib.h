/* Shared by the differential tests: results go to out[], compared between
 * a gcc build and the vmcc build running on the firmware's VM. */
#include "vmcc.h"
int out[256];
int nout;
static void put(int v) { if (nout < 256) out[nout] = v; nout++; }
static unsigned rng_state = 12345u;
static unsigned rnd(void) { rng_state = rng_state * 1103515245u + 12345u; return rng_state; }
