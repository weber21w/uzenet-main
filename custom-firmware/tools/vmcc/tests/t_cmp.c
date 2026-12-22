#include "testlib.h"
static const int edge[] = { 0, 1, -1, 2, -2, 0x3FFFFFFF, -0x40000000, 0x7FFFFFFF, (int)0x80000000,
                            (int)0x80000001, 0x7FFFFFFE, 100, -100, 65535, -65536 };
#define N ((int)(sizeof(edge) / sizeof(edge[0])))
int main(void)
{
    int i, j;
    for (i = 0; i < N; i++) {
        int bits = 0, ubits = 0;
        for (j = 0; j < N; j++) {
            int a = edge[i], b = edge[j];
            unsigned ua = a, ub = b;
            int r = (a < b) | (a <= b) << 1 | (a > b) << 2 | (a >= b) << 3 | (a == b) << 4 | (a != b) << 5;
            int u = (ua < ub) | (ua <= ub) << 1 | (ua > ub) << 2 | (ua >= ub) << 3;
            bits = bits * 7 + r;
            ubits = ubits * 7 + u;
            /* branch forms */
            if (a < b) bits += 1000;
            if (ua > ub) ubits += 3;
            if (!(a >= b)) bits ^= 0x55;
        }
        put(bits);
        put(ubits);
        put(edge[i] < 0); put(edge[i] > 0); put((unsigned)edge[i] > 0u); put((unsigned)edge[i] >= 0u);
        put(edge[i] < 5); put(edge[i] >= -3);
    }
    {   /* narrow types compare fast */
        signed char c = -5; unsigned char uc = 250; short s = -30000; unsigned short us = 60000;
        put(c < uc); put(s < us); put(uc > 200); put(us > 59999); put(c == -5);
    }
    return 0;
}
