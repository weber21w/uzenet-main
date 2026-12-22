#include "testlib.h"
int grid[4][5];
char msg[] = "Hello, VM!";
const char *greet = "world";
short shorts[6] = { -1, -32768, 32767, 1234, -4321, 0 };
unsigned short ushorts[3] = { 65535, 40000, 7 };
signed char sc[4] = { -128, -1, 0, 127 };
unsigned char uc[4] = { 255, 128, 1, 0 };
static int sum(const int *p, int n) { int s = 0; while (n--) s += *p++; return s; }
static void fill(int *p, int n, int v) { int i; for (i = 0; i < n; i++) p[i] = v + i; }
int main(void)
{
    int i, j;
    int local[8];
    char buf[16] = "abc";
    int *p, *q;
    for (i = 0; i < 4; i++) for (j = 0; j < 5; j++) grid[i][j] = i * 10 + j;
    put(grid[2][3]); put(sum(grid[1], 5)); put(sum(&grid[0][0], 20));
    fill(local, 8, 100);
    put(sum(local, 8));
    p = &local[2]; q = &local[7];
    put((int)(q - p)); put(*(p + 3)); put(p[-1]); put(q > p); put(p == &local[2]);
    *p += 5; p[1] *= 3; (*q)--; ++*p;
    put(local[2]); put(local[3]); put(local[7]);
    for (i = 0; msg[i]; i++) put(msg[i]);
    put(strlen(msg)); put(strlen(greet)); put(greet[4]);
    put(buf[0] + buf[1] + buf[2] + buf[3] + buf[15]);
    for (i = 0; i < 6; i++) put(shorts[i]);
    for (i = 0; i < 3; i++) put(ushorts[i]);
    for (i = 0; i < 4; i++) { put(sc[i]); put(uc[i]); }
    sc[0]++; uc[0]++; shorts[2]++; ushorts[0]++;
    put(sc[0]); put(uc[0]); put(shorts[2]); put(ushorts[0]);
    {
        char c = (char)200; unsigned char u = (unsigned char)-3; short s = (short)70000;
        put(c); put(u); put(s); put((unsigned short)-2); put((signed char)0x1FF);
    }
    memset(local, 0, sizeof local);
    put(sum(local, 8));
    memcpy(local, grid[3], 5 * sizeof(int));
    put(sum(local, 8));
    put(memcmp(msg, "Hello", 5)); put(strcmp("abc", "abd") < 0);
    return 0;
}
