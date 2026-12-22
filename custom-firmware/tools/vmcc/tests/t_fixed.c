#include "testlib.h"
static fixed fsqrt(fixed x)
{
    fixed r = x > FIX_ONE ? x / 2 : FIX_ONE;
    int i;
    if (x <= 0) return 0;
    for (i = 0; i < 20; i++) r = (r + __divq(x, r)) / 2;
    return r;
}
int main(void)
{
    int i;
    fixed a = FIX(3), b = FIX(1) / 4;
    put(__mulq(a, b)); put(__divq(a, b)); put(__mulq(-a, b)); put(__divq(FIX(1), FIX(3)));
    for (i = 1; i < 20; i++) put(fsqrt(FIX(i)));
    put(FIX_INT(__mulq(FIX(100), FIX(100))));
    return 0;
}
