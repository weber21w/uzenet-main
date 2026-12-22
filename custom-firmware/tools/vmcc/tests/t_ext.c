/* Exercises the v1 extended ISA paths: frames and offsets past the short
 * load/store range, absolute global access, sign/zero-extending loads,
 * MUL/DIV/MOD by constants and variables, and all compare conditions. */
#include "testlib.h"
struct big { int pad[40]; signed char sc; unsigned char uc; short ss; unsigned short us; int tail[30]; };
struct big G;
signed char gsc[300];
unsigned short gus[300];
static int sum_frame(int seed)
{
    int a[150];            /* 600-byte frame: params live past +127 */
    int i, s = 0;
    for (i = 0; i < 150; i++) a[i] = seed * i - 1000;
    for (i = 149; i >= 0; i -= 7) s += a[i] ^ i;
    return s;
}
static int divs(int x)
{
    int h = 0;
    h = h * 31 + x / 3;   h = h * 31 + x % 3;
    h = h * 31 + x / -7;  h = h * 31 + x % -7;
    h = h * 31 + x / 8;   h = h * 31 + x % 8;
    h = h * 31 + x / -16; h = h * 31 + x % 16;
    h = h * 31 + (int)((unsigned)x / 10u) + (int)((unsigned)x % 10u);
    h = h * 31 + (int)((unsigned)x / 64u) + (int)((unsigned)x % 64u);
    h = h * 31 + x * 1000003 + x * -9 + x * 65536;
    return h;
}
int main(void)
{
    int i, h;
    struct big l;
    int vals[] = { 0, 1, -1, 7, -7, 100, -100, 0x7FFFFFFF, (int)0x80000000, 123456789, -987654321, 65535, -65536 };
    int n = sizeof vals / sizeof vals[0];
    put(sum_frame(3)); put(sum_frame(-11));
    for (i = 0; i < 300; i++) { gsc[i] = (signed char)(i * 37); gus[i] = (unsigned short)(i * 4099); }
    h = 0;
    for (i = 0; i < 300; i += 13) h = h * 33 + gsc[i] + gus[i];
    put(h);
    put(gsc[299]); put(gus[299]); put(gsc[200]);
    G.sc = -5; G.uc = 250; G.ss = -30000; G.us = 60000; G.tail[29] = 77;
    l = G;
    put(l.sc); put(l.uc); put(l.ss); put(l.us); put(l.tail[29]);
    l.sc += 100; l.uc += 10; l.ss -= 3000; l.us += 6000;
    put(l.sc); put(l.uc); put(l.ss); put(l.us);
    for (i = 0; i < n; i++) if (vals[i] != (int)0x80000000) put(divs(vals[i]));
    for (i = 0; i < n; i++) {
        int j;
        for (j = 0; j < n; j++) {
            int a = vals[i], b = vals[j];
            unsigned ua = (unsigned)a, ub = (unsigned)b;
            int m = (a < b) | (a <= b) << 1 | (a > b) << 2 | (a >= b) << 3 |
                    (ua < ub) << 4 | (ua <= ub) << 5 | (ua > ub) << 6 | (ua >= ub) << 7;
            if (b && !(b == -1 && a == (int)0x80000000)) m ^= (a % b == 0) << 8;
            m ^= (a * b) & 0x7FFF0000;
            put(m);
        }
    }
    return 0;
}
