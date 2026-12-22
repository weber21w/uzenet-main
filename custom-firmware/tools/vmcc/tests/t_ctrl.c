#include "testlib.h"
static int calls;
static int side(int v) { calls++; return v; }
static int classify(int v)
{
    switch (v) {
    case 0: return 10;
    case 1:
    case 2: return 20;
    case -5: return 30;
    case 1000000: return 40;
    case 7: v += 100;   /* fall through */
    case 8: return v + 1;
    default: return -1;
    }
}
int main(void)
{
    int i, j, s;
    for (i = -6; i < 10; i++) put(classify(i));
    put(classify(1000000));
    s = 0;
    for (i = 0; i < 10; i++) {
        if (i == 3) continue;
        if (i == 8) break;
        for (j = 0; j < 5; j++) {
            if (j > i) break;
            s += i * j;
        }
    }
    put(s);
    i = 0; s = 0;
    do { s += i; i++; } while (i < 5);
    put(s);
    i = 10; while (i--) s += i;
    put(s); put(i);
    calls = 0;
    put(side(0) && side(1)); put(calls);
    put(side(1) || side(1)); put(calls);
    put(side(1) && side(2) && side(0)); put(calls);
    put(side(0) || side(0) || side(3)); put(calls);
    put(i > 0 ? 5 : 6); put(i < 0 ? side(7) : side(8)); put(calls);
    /* goto */
    i = 0;
again:
    i++;
    if (i < 5) goto again;
    put(i);
    /* nested ternary and comma */
    for (i = 0; i < 5; i++) put(i == 0 ? 100 : i == 1 ? 200 : (s = i, s * 2));
    return 0;
}
