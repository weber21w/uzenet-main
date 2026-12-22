"""Random C expression programs for differential testing (no undefined
behaviour under -fwrapv: divisors are forced positive, shift counts masked)."""
import random

VARS = ['a', 'b', 'c', 'd', 'ua', 'ub', 'sc', 'us']


def expr(r, depth):
    if depth <= 0 or r.random() < 0.15:
        k = r.random()
        if k < 0.6:
            return r.choice(VARS)
        if k < 0.8:
            return str(r.choice([0, 1, 2, 3, 7, 15, 16, 100, 255, 1000, 32767, 65535, 70000, 123456789]))
        return '(%d)' % r.choice([-1, -2, -100, -32768, -70000])
    d = depth - 1
    k = r.randrange(12)
    if k < 4:
        op = r.choice(['+', '-', '*', '&', '|', '^', '+', '-'])
        return '(%s %s %s)' % (expr(r, d), op, expr(r, d))
    if k == 4:
        op = r.choice(['/', '%'])
        return '(%s %s ((%s & 15) + 1))' % (expr(r, d), op, expr(r, d))
    if k == 5:
        op = r.choice(['<<', '>>'])
        return '(%s %s (%s & 31))' % (expr(r, d), op, expr(r, d))
    if k == 6:
        op = r.choice(['<', '<=', '>', '>=', '==', '!='])
        return '(%s %s %s)' % (expr(r, d), op, expr(r, d))
    if k == 7:
        return '(%s ? %s : %s)' % (expr(r, d), expr(r, d), expr(r, d))
    if k == 8:
        return '(%s %s %s)' % (expr(r, d), r.choice(['&&', '||']), expr(r, d))
    if k == 9:
        return '%s(%s)' % (r.choice(['-', '~', '!']), expr(r, d))
    if k == 10:
        return '((%s)%s)' % (r.choice(['signed char', 'unsigned char', 'short', 'unsigned short',
                                       'unsigned', 'int']), expr(r, d))
    return '%s(%s, %s)' % (r.choice(['mix', 'pick']), expr(r, d), expr(r, d))


def program(seed, n=60):
    r = random.Random(seed)
    lines = ['#include "testlib.h"',
             'static int mix(int x, int y) { return x * 3 - y; }',
             'static int pick(int x, int y) { return x > y ? x : y; }',
             'int main(void)', '{',
             '    int a, b, c, d, i; unsigned ua, ub; signed char sc; unsigned short us;',
             '    unsigned h = 0;',
             '    for (i = 0; i < 4; i++) {',
             '        a = (int)rnd(); b = (int)rnd(); b >>= rnd() & 31; c = (int)(rnd() & 255) - 128;',
             '        d = (int)rnd() >> 16; ua = rnd(); ub = rnd(); ub >>= rnd() & 31;',
             '        sc = (signed char)rnd(); us = (unsigned short)rnd();']
    for k in range(n):
        e = expr(r, r.randrange(2, 6 if seed < 1000 else 9))
        lines.append('        h = h * 31u + (unsigned)(%s);' % e)
        if k % 10 == 9:
            lines.append('        put((int)h);')
    lines += ['    }', '    return 0;', '}', '']
    return '\n'.join(lines)
