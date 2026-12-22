#include "testlib.h"
typedef int (*binop)(int, int);
static int add(int a, int b) { return a + b; }
static int sub(int a, int b) { return a - b; }
static int mul(int a, int b) { return a * b; }
static binop ops[3] = { add, sub, mul };
static int many(int a, int b, int c, int d, int e, int f, int g, int h, int i, int j)
{
    return a - b + c * 2 - d + e * 3 - f + g * 4 - h + i * 5 - j;
}
static int apply(binop f, int a, int b) { return f(a, b); }
static int counter(void) { static int n = 10; return n++; }
static int ack(int m, int n)
{
    if (m == 0) return n + 1;
    if (n == 0) return ack(m - 1, 1);
    return ack(m - 1, ack(m, n - 1));
}
static void swap(int *a, int *b) { int t = *a; *a = *b; *b = t; }
static int g1(int x) { return x * 3; }
int main(void)
{
    int i, x = 4, y = 9;
    for (i = 0; i < 3; i++) put(ops[i](7, 3));
    put(apply(sub, 100, 1)); put(apply(ops[2], 6, 7));
    put(many(1, 2, 3, 4, 5, 6, 7, 8, 9, 10));
    put(counter()); put(counter()); put(counter());
    put(ack(2, 3));
    swap(&x, &y); put(x); put(y);
    /* calls inside expressions keep other temporaries alive */
    put(g1(1) + g1(2) * g1(3) - (g1(4) - g1(5)));
    put(add(g1(add(1, 2)), mul(g1(2), add(3, g1(1)))));
    {
        int a = 1, b = 2, c = 3, d = 4, e = 5;
        put((a + b) * (c + g1(d)) + (e - g1(a) * (b + c)));
    }
    return 0;
}
