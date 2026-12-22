#include "testlib.h"
/* enough code that branches and calls need the long forms */
#define B4(x) x x x x
#define B16(x) B4(B4(x))
#define B64(x) B4(B16(x))
static int far_away(int v) { return v * 2 + 1; }
int main(void)
{
    int i, s = 0;
    for (i = 0; i < 3; i++) {
        B64(s += i ^ s; s -= s >> 3;)
        if (s & 1) s += 5;
    }
    put(s);
    put(far_away(20));
    return 0;
}
static int unused_but_present(int v) { B64(v += v >> 1;) return v; }
