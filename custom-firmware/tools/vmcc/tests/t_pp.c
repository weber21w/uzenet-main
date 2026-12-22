#include "testlib.h"
#define SQR(x) ((x) * (x))
#define CAT(a, b) a##b
#define STR(x) #x
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define N 4
#if N > 3 && defined(SQR)
#define BIG 1
#else
#define BIG 0
#endif
#ifdef UNDEFINED_THING
#error should not happen
#elif N == 4
#define FOUR 4
#endif
enum { RED, GREEN = 5, BLUE, LAST = BLUE + 10 };
int main(void)
{
    int CAT(my, var) = 7;
    const char *s = STR(hello world);
    put(SQR(N + 1)); put(myvar); put(s[0]); put(s[5]); put(BIG); put(FOUR);
    put(MAX(3, 9)); put(RED); put(GREEN); put(BLUE); put(LAST);
    put('\n'); put('\x41'); put('\101'); put(0x10 + 010 + 0b11);
    return 0;
}
