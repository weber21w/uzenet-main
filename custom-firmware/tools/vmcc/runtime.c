/* vmcc runtime: a few string/memory functions. Only the functions a program
 * actually reaches are linked in, and a program may define its own instead.
 */

void *memcpy(void *dst, const void *src, unsigned n)
{
    __memop(0, dst, src, n);
    return dst;
}

void *memset(void *dst, int c, unsigned n)
{
    __memop(1, dst, c, n);
    return dst;
}

int memcmp(const void *a, const void *b, unsigned n)
{
    return __memop(2, a, b, n);
}

unsigned strlen(const char *s)
{
    const char *p = s;
    while (*p) p++;
    return (unsigned)(p - s);
}

int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return (unsigned char)*a - (unsigned char)*b;
}
