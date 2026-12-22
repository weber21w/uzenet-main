#include "testlib.h"
static const int edge[] = { 0, 1, -1, 2, -2, 7, -7, 100, -100, 32767, -32768, 32768, 65535, 65536,
                            -65536, 123456789, -123456789, 0x7FFFFFFF, (int)0x80000000, 0x12345678 };
#define NEDGE ((int)(sizeof(edge) / sizeof(edge[0])))
int main(void)
{
    int i, j;
    unsigned h = 0;
    for (i = 0; i < NEDGE; i++)
        for (j = 0; j < NEDGE; j++) {
            int a = edge[i], b = edge[j];
            unsigned ua = (unsigned)a, ub = (unsigned)b;
            h = h * 31u + (unsigned)(a + b);
            h = h * 31u + (unsigned)(a - b);
            h = h * 31u + (unsigned)(a * b);
            h = h * 31u + (ua * ub);
            if (b != 0 && !(a == (int)0x80000000 && b == -1)) {
                h = h * 31u + (unsigned)(a / b);
                h = h * 31u + (unsigned)(a % b);
            }
            if (ub != 0) {
                h = h * 31u + ua / ub;
                h = h * 31u + ua % ub;
            }
            h = h * 31u + (unsigned)(a & b) + (unsigned)(a | b) * 3u + (unsigned)(a ^ b) * 5u;
        }
    put((int)h);
    /* shifts */
    for (i = 0; i < 32; i++) {
        put((0x12345678 << i) ^ ((int)0x87654321 >> i) ^ (int)(0x87654321u >> i) * 3);
        if (i % 8 == 0) { put(0x12345678 << i); put((int)0x87654321 >> i); put((int)(0x87654321u >> i)); }
    }
    /* constant multiply and divide paths */
    for (i = 0; i < NEDGE; i++) {
        int a = edge[i];
        unsigned m = 0;
        m = m * 33u + (unsigned)(a * 3); m = m * 33u + (unsigned)(a * -5);
        m = m * 33u + (unsigned)(a * 1000); m = m * 33u + (unsigned)(a * 65536);
        m = m * 33u + (unsigned)(a * 70000); m = m * 33u + (unsigned)(a * -1);
        put((int)m);
        m = 0;
        m = m * 33u + (unsigned)(a / 4); m = m * 33u + (unsigned)(a % 8);
        m = m * 33u + (unsigned)(a / 1024); m = m * 33u + (unsigned)(a % 1);
        m = m * 33u + (unsigned)(a / 3); m = m * 33u + (unsigned)a / 16u;
        m = m * 33u + (unsigned)a % 32u;
        put((int)m);
    }
    /* unary */
    for (i = 0; i < NEDGE; i++) { put(-edge[i]); put(~edge[i]); put(!edge[i]); }
    return 0;
}
