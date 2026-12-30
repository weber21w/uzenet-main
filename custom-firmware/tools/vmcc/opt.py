"""Optimizer for vmcc: rewrites one function's assembly items before assembly.

The code generator computes everything in r1..r7 and copies to and from the
register variables. With liveness for the whole function and value tracking
inside each basic block, this pass
  - uses a copy's source instead of the copy, and computes results where they
    are wanted, so that the copies die;
  - drops compares with zero after an instruction that has set those flags,
    constants a register already holds, and loads of a value still at hand;
  - turns  address = &table + index; load [address]  into one EXT load;
  - deletes what nobody reads.
Nothing changes in what a program stores, calls or returns.
"""
import isa as I

ALLREGS = frozenset(range(1, 15))
F = 'F'                                     # the flags
CALL_CLOBBER = frozenset([1, 2, 3, 4, 5, 6, 7, 14, F])
RET_LIVE = frozenset([1, 8, 9, 10, 11, 12, 13])
B1 = (I.B_NOT, I.B_MOV, I.B_SXTB, I.B_ZXTH)
LD_SHORT = {I.X_LD8: (I.LD8, 1), I.X_LD16: (I.LD16, 2), I.X_LD32: (I.LD32, 4)}
ST_SHORT = {I.X_ST8: (I.ST8, 1), I.X_ST16: (I.ST16, 2), I.X_ST32: (I.ST32, 4)}
SHORT_LD = {v[0]: (k, v[1]) for k, v in LD_SHORT.items()}
SHORT_ST = {v[0]: (k, v[1]) for k, v in ST_SHORT.items()}
WIDTH = {I.X_LD8: 1, I.X_LD8S: 1, I.X_LD16: 2, I.X_LD16U: 2, I.X_LD32: 4,
         I.X_ST8: 1, I.X_ST16: 2, I.X_ST32: 4}


class N:
    """One instruction. t: kind; d: register written; s: registers read.
    tied: d is also s[0] and both must stay the same register."""
    __slots__ = ('t', 'op', 'd', 's', 'v', 'sym', 'item')

    def __init__(self, t, op=None, d=None, s=(), v=0, sym=None, item=None):
        self.t, self.op, self.d, self.s, self.v, self.sym, self.item = t, op, d, list(s), v, sym, item

    @property
    def tied(self):
        return self.t in ('addi', 'bit2')

    def defs(self):
        if self.t in ('call', 'callr'):
            return CALL_CLOBBER
        if self.t == 'sys':
            return frozenset([1, 2])
        r = set() if self.d is None else {self.d}
        if self.t in ('addi', 'ldc', 'lds', 'op3', 'bit2', 'bit1', 'cmp'):
            r.add(F)
        return r

    def uses(self):
        if self.t in ('call', 'callr'):
            return set(self.s) | {8, 9, 10, 11, 12, 13}
        if self.t == 'sys':
            return ALLREGS
        if self.t == 'ret':
            return RET_LIVE
        if self.t == 'jmpr':
            return set(self.s)
        if self.t == 'raw':
            return ALLREGS | {F}
        r = set(self.s)
        if self.t == 'br' and self.op != I.ALWAYS:
            r.add(F)
        r.discard(0)
        return r

    def pure(self):
        return self.t in ('addi', 'ldc', 'lds', 'op3', 'bit2', 'bit1', 'cmp', 'ld', 'ldcode')


def s32(v):
    v &= 0xFFFFFFFF
    return v - (1 << 32) if v >> 31 else v


def decode(it):
    k = it[0]
    if k == 'label':
        return N('label', sym=it[1])
    if k == 'br':
        return N('br', it[1], sym=it[2])
    if k == 'call':
        return N('call', sym=it[1])
    if k == 'jt':
        return N('jt', item=it)
    if k == 'ldi16':
        return N('ldc', d=it[1], v=it[2])
    if k == 'ldsym':
        return N('lds', d=it[1], v=it[3], sym=it[2])
    if k == 'extsym':
        if it[1] in ST_SHORT:
            return N('st', it[1], s=[0, it[2]], v=it[4], sym=it[3])
        return N('ld', it[1], it[2], [0], it[4], it[3])
    w = it[1] if k == 'ins' else it[1][0]
    op, rd, ra, rb = w >> 12, (w >> 8) & 15, (w >> 4) & 15, w & 15
    if k == 'words':
        if op == I.CALL and rd == I.X_LDI32:
            return N('ldc', d=rb, v=s32(it[1][1] | it[1][2] << 16))
        if op == I.CALL and rd in ST_SHORT:
            return N('st', rd, s=[rb, ra], v=I.s16(it[1][1]))
        if op == I.CALL and rd in WIDTH:
            return N('ld', rd, ra, [rb], I.s16(it[1][1]))
        return N('raw', item=it)
    if op == I.SYS:
        return N('addi', d=rd, s=[rd], v=I.s8(w & 255)) if rd else N('sys', item=it)
    if op == I.LDI8:
        return N('ldc', d=rd, v=I.s8(w & 255))
    if op in (I.ADD, I.SUB, I.MULQ16, I.DIVQ16):
        return N('op3', op, rd, [ra, rb])
    if op == I.BIT:
        if rb == I.B_CMP:
            return N('cmp', s=[rd, ra])
        return N('bit1', rb, rd, [ra]) if rb in B1 else N('bit2', rb, rd, [rd, ra])
    if op in SHORT_LD:
        return N('ld', SHORT_LD[op][0], rd, [ra], rb * SHORT_LD[op][1])
    if op in SHORT_ST:
        return N('st', SHORT_ST[op][0], s=[ra, rd], v=rb * SHORT_ST[op][1])
    if op == I.CALL:
        if rd == I.CALL_RET:
            return N('ret', item=it)
        if rd == I.CALL_REG:
            return N('callr', s=[rb])
        if rd == I.X_JMP_REG:
            return N('jmpr', s=[rb])
        if rd == I.X_LD_CODE16:
            return N('ldcode', d=ra, s=[rb])
    return N('raw', item=it)


def encode(n):
    t = n.t
    if t == 'label':
        return ('label', n.sym)
    if t == 'br':
        return ('br', n.op, n.sym)
    if t == 'call':
        return ('call', n.sym)
    if t in ('jt', 'raw', 'sys', 'ret'):
        return n.item
    if t == 'ldc':
        v = s32(n.v)
        if -128 <= v <= 127:
            return ('ins', I.enci(I.LDI8, n.d, v))
        if -32768 <= v <= 32767:
            return ('ldi16', n.d, v)
        return ('words', [I.enc(I.CALL, I.X_LDI32, 0, n.d), v & 0xFFFF, (v >> 16) & 0xFFFF])
    if t == 'lds':
        return ('ldsym', n.d, n.sym, n.v)
    if t == 'addi':
        return ('ins', I.enci(I.ADDI, n.d, n.v))
    if t == 'op3':
        return ('ins', I.enc(n.op, n.d, n.s[0], n.s[1]))
    if t == 'bit2':
        return ('ins', I.enc(I.BIT, n.d, n.s[1], n.op))
    if t == 'bit1':
        return ('ins', I.enc(I.BIT, n.d, n.s[0], n.op))
    if t == 'cmp':
        return ('ins', I.enc(I.BIT, n.s[0], n.s[1], I.B_CMP))
    if t in ('ld', 'st'):
        r = n.d if t == 'ld' else n.s[1]
        base = n.s[0]
        if n.sym is not None:
            return ('extsym', n.op, r, n.sym, n.v) if base == 0 else ('extidx', n.op, r, n.sym, n.v, base)
        short = (LD_SHORT if t == 'ld' else ST_SHORT).get(n.op)
        if short and n.v >= 0 and n.v % short[1] == 0 and n.v // short[1] < 16:
            return ('ins', I.enc(short[0], r, base, n.v // short[1]))
        return ('words', [I.enc(I.CALL, n.op, r, base), n.v & 0xFFFF])
    if t == 'callr':
        return ('ins', I.enc(I.CALL, I.CALL_REG, 0, n.s[0]))
    if t == 'jmpr':
        return ('ins', I.enc(I.CALL, I.X_JMP_REG, 0, n.s[0]))
    if t == 'ldcode':
        return ('ins', I.enc(I.CALL, I.X_LD_CODE16, n.d, n.s[0]))
    raise AssertionError(t)


class Block:
    __slots__ = ('labels', 'code', 'succ', 'out')


def blocks(ns):
    """Split into basic blocks; each starts at a label or after a jump."""
    out = []
    b = None

    def new():
        nb = Block()
        nb.labels, nb.code, nb.succ, nb.out = [], [], [], frozenset()
        out.append(nb)
        return nb
    for n in ns:
        if n.t == 'label':
            if b is None or b.code:
                b = new()
            b.labels.append(n.sym)
            continue
        if b is None:
            b = new()
        b.code.append(n)
        if n.t in ('br', 'ret', 'jmpr', 'jt'):
            b = None
    return out


def link(bs):
    at = {l: b for b in bs for l in b.labels}
    tables = [at[l] for b in bs for n in b.code if n.t == 'jt' for l in n.item[1]]
    for i, b in enumerate(bs):
        last = b.code[-1] if b.code else None
        b.succ = []
        if last is not None and last.t == 'br':
            b.succ.append(at[last.sym])
        if last is not None and last.t == 'jmpr':
            b.succ += tables
        elif not (last is not None and (last.t in ('ret', 'jt') or (last.t == 'br' and last.op == I.ALWAYS))):
            if i + 1 < len(bs):
                b.succ.append(bs[i + 1])


def live_before(code, live):
    live = set(live)
    for n in reversed(code):
        live -= n.defs()
        live |= n.uses()
    return live


def liveness(bs):
    link(bs)
    ins = {id(b): frozenset() for b in bs}
    changed = True
    while changed:
        changed = False
        for b in reversed(bs):
            o = frozenset().union(*[ins[id(s)] for s in b.succ]) if b.succ else frozenset()
            i = frozenset(live_before(b.code, o))
            b.out = o
            if i != ins[id(b)]:
                ins[id(b)] = i
                changed = True
    return ins


def forward(b, start):
    """Value tracking through one block. start: what is known on entry."""
    same = dict(start[0])     # register -> older register with the same value
    const = dict(start[1])    # register -> ('c', value) or ('s', symbol, addend)
    addr = dict(start[2])     # register -> (symbol, addend, index register)
    mem = dict(start[3])      # (load kind, base, symbol, offset) -> register holding it
    flags = None              # (register, exact): the flags are those of its value
    changed = False
    out = []

    def forget(r):
        nonlocal flags
        same.pop(r, None)
        const.pop(r, None)
        addr.pop(r, None)
        for k in [k for k, v in same.items() if v == r]:
            del same[k]
        for k in [k for k, v in addr.items() if v[2] == r]:
            del addr[k]
        for k in [k for k, v in mem.items() if v == r or k[1] == r]:
            del mem[k]
        if flags and flags[0] == r:
            flags = None

    for n in b.code:
        # sources: the oldest register with that value
        for i, r in enumerate(n.s):
            if i == 0 and n.tied:
                continue
            if r in same and n.t not in ('sys', 'call', 'ret'):
                n.s[i] = same[r]
                changed = True
        if n.t in ('ld', 'st') and n.s[0] in addr and n.sym is None:
            sym, add, idx = addr[n.s[0]]
            n.sym, n.v, n.s[0] = sym, n.v + add, idx
            changed = True
        if n.t in ('ld', 'st') and n.sym is None and n.s[0] and const.get(n.s[0], ' ')[0] == 's':
            _, n.sym, add = const[n.s[0]]
            n.v += add
            n.s[0] = 0
            changed = True
        # x + 0, a value that is there already
        if n.t == 'op3' and n.op == I.ADD and 0 in n.s:
            n.t, n.op, n.s = 'bit1', I.B_MOV, [n.s[0] or n.s[1]]
            changed = True
            # as flags go this equals a move: V and C differ, and nobody tests them after x + 0
        # address + constant, both known
        if n.t == 'op3' and n.op == I.ADD and flags_dead(n):
            c, d = const.get(n.s[0]), const.get(n.s[1])
            if c and d and c[0] == 'c':
                c, d = d, c
            if c and d and c[0] == 's' and d[0] == 'c' and 0 <= c[2] + d[1] < 32768:
                n.t, n.op, n.s, n.sym, n.v = 'lds', None, [], c[1], c[2] + d[1]
                changed = True
        if n.t in ('ldc', 'lds'):
            k = ('c', s32(n.v)) if n.t == 'ldc' else ('s', n.sym, n.v)
            if const.get(n.d) == k and flags_dead(n):
                changed = True
                continue
        if n.t == 'ld':
            k = (n.op, n.s[0], n.sym, n.v)
            r = mem.get(k)
            if r is not None:
                if r == n.d:
                    changed = True
                    continue
                n.item = None
                n.t, n.op, n.s, n.v, n.sym = 'bit1', I.B_MOV, [r], 0, None
                changed = True
                if not flags_dead(n):          # a move touches the flags, a load does not
                    n.t, n.op, n.s, n.v, n.sym = 'ld', k[0], [k[1]], k[3], k[2]
        if n.t == 'cmp' and n.s[1] == 0 and flags and same.get(flags[0], flags[0]) == n.s[0]:
            if flags[1] or n.v == 1:           # v: only tested for zero or not
                changed = True
                continue
        # effects
        if n.t == 'st':
            w = WIDTH[n.op]
            for k in list(mem):
                same_base = k[1] == n.s[0] and k[2] == n.sym
                apart = same_base and (k[3] + WIDTH[k[0]] <= n.v or n.v + w <= k[3])
                if not apart:
                    del mem[k]
            if n.op == I.X_ST32 and n.s[1]:
                mem[(I.X_LD32, n.s[0], n.sym, n.v)] = n.s[1]
        elif n.t in ('call', 'callr', 'sys', 'raw'):
            mem.clear()
            for r in (CALL_CLOBBER if n.t != 'raw' else ALLREGS | {F}):
                if r != F:
                    forget(r)
            flags = None
        elif n.d is not None:
            d = n.d
            before = None
            if n.t == 'op3' and n.op == I.ADD:
                for x, y in ((0, 1), (1, 0)):
                    c = const.get(n.s[x])
                    if c and c[0] == 's' and n.s[y] not in (0, d) and n.s[y] not in const:
                        before = (c[1], c[2], n.s[y])
            if n.t == 'addi' and d in const and const[d][0] == 's':
                before = ('s', const[d][1], const[d][2] + n.v)
            src = n.s[0] if n.t == 'bit1' and n.op == I.B_MOV else None
            keep = const.get(src) if src else None
            if src == d:
                if flags_dead(n):
                    changed = True
                    continue
            else:
                forget(d)
            if src is not None and src != d:
                if src == 13:
                    pass                       # the stack pointer moves
                elif src:
                    same[d] = src
                    if keep:
                        const[d] = keep
                    if src in addr:
                        addr[d] = addr[src]
                else:
                    const[d] = ('c', 0)
            elif n.t == 'ldc':
                const[d] = ('c', s32(n.v))
            elif n.t == 'lds':
                const[d] = ('s', n.sym, n.v)
            elif n.t == 'addi':
                const.pop(d, None)
                if before:
                    const[d] = before
            elif before:
                addr[d] = before
            if n.t == 'ld' and n.s[0] != d:
                mem[(n.op, n.s[0], n.sym, n.v)] = d
        if n.t == 'cmp':
            flags = None
        elif n.t in ('bit1', 'bit2', 'ldc', 'lds'):
            flags = (n.d, True)
        elif n.t in ('op3', 'addi'):
            flags = (n.d, n.op in (I.MULQ16, I.DIVQ16))
        out.append(n)
    b.code = out
    return changed, (same, const, addr, mem)


_dead = {}


def flags_dead(n):
    return _dead.get(id(n), False)


def mark(bs):
    """Which instructions leave flags that nobody reads; which compares are only tested for zero."""
    _dead.clear()
    for b in bs:
        live = F in b.out
        cond = None if live else ()
        for n in reversed(b.code):
            if n.t == 'br' and n.op != I.ALWAYS:
                live = True
                cond = None if cond is None else (n.op,)
                continue
            if F in n.defs():
                _dead[id(n)] = not live
                if n.t == 'cmp':
                    n.v = 1 if live and cond and cond[0] in (I.EQ, I.NE) else 0
                live = False
                cond = ()
            else:
                _dead[id(n)] = not live


def coalesce(b):
    """op rT, ..; mov rX, rT  with rT dead afterwards: compute in rX."""
    code = b.code
    changed = False
    live = set(b.out)
    after = [None] * len(code)
    for i in range(len(code) - 1, -1, -1):
        after[i] = set(live)
        live -= code[i].defs()
        live |= code[i].uses()
    for i, m in enumerate(code):
        if m.t != 'bit1' or m.op != I.B_MOV or not m.s[0] or m.d in (0, 13) or m.s[0] == m.d:
            continue
        t, x = m.s[0], m.d
        if t not in (1, 2, 3, 4, 5, 6, 7, 14) or t in after[i]:
            continue
        j = i - 1
        ok = False
        while j >= 0:
            n = code[j]
            if n.t in ('call', 'callr', 'sys', 'raw', 'jt', 'jmpr'):
                break
            if n.d == t and not n.tied:        # the value starts here
                ok = True
                break
            if n.d == x or x in n.s:
                break
            j -= 1
        if not ok:
            continue
        if any(n.t in ('br',) for n in code[j:i]):
            continue
        for n in code[j:i]:
            if n is not code[j]:
                n.s = [x if r == t else r for r in n.s]
            if n.d == t:
                n.d = x
        # the move's flags were those of the value; drop it if they are the same or unread
        m.s = [x]
        changed = True
        after = None
        break
    return changed


def dce(b):
    live = set(b.out)
    out = []
    changed = False
    for n in reversed(b.code):
        d = n.defs()
        selfmove = n.t == 'bit1' and n.op == I.B_MOV and n.s[0] == n.d and F not in live
        if (n.pure() and not (d & live)) or selfmove:
            changed = True
            continue
        live -= d
        live |= n.uses()
        out.append(n)
    b.code = out[::-1]
    return changed


def hoist(bs):
    """A join that starts with  mov rX, rT  (rT dead after it): do that at the end
    of each way in, where it can merge with what computes rT."""
    preds = {}
    for b in bs:
        for s in b.succ:
            preds.setdefault(id(s), []).append(b)
    for b in bs:
        if not b.code:
            continue
        m = b.code[0]
        if m.t != 'bit1' or m.op != I.B_MOV or m.s[0] not in (1, 2, 3, 4, 5, 6, 7) or m.d in (0, 13):
            continue
        live = live_before(b.code[1:], b.out)
        if m.s[0] in live or F in live:
            continue
        ps = preds.get(id(b), [])
        if len(ps) < 2 or len(ps) > 3 or any(len(p.succ) != 1 or p is b for p in ps):
            continue
        t = m.s[0]
        if not all(any(n.d == t for n in p.code[-6:]) for p in ps):
            continue
        for p in ps:
            c = N('bit1', I.B_MOV, m.d, [t])
            at = len(p.code) - (1 if p.code and p.code[-1].t == 'br' else 0)
            p.code.insert(at, c)
        b.code.pop(0)
        return True
    return False


def thread(bs):
    """Jumps to a jump go straight to its target; blocks nobody reaches go."""
    at = {l: i for i, b in enumerate(bs) for l in b.labels}
    changed = False
    for b in bs:
        n = b.code[-1] if b.code else None
        if n is None or n.t != 'br':
            continue
        for _ in range(8):
            i = at[n.sym]
            while i < len(bs) and not bs[i].code:
                i += 1
            if i == len(bs) or bs[i].code[0].t != 'br' or bs[i].code[0].op != I.ALWAYS or bs[i].code[0].sym == n.sym:
                break
            n.sym = bs[i].code[0].sym
            changed = True
    # br cc over;  br always far;  over:   ->   br !cc far
    for i in range(len(bs) - 2):
        n, m = bs[i].code[-1:], bs[i + 1].code
        if (n and n[0].t == 'br' and n[0].op in I.INV and n[0].sym in bs[i + 2].labels and not bs[i + 1].labels
                and len(m) == 1 and m[0].t == 'br' and m[0].op == I.ALWAYS):
            n[0].op, n[0].sym = I.INV[n[0].op], m[0].sym
            m.clear()
            changed = True
    link(bs)
    seen, work = set(), [bs[0]]
    while work:
        b = work.pop()
        if id(b) not in seen:
            seen.add(id(b))
            work += b.succ
    keep = [b for b in bs if id(b) in seen or any(n.t == 'jt' for n in b.code)]
    if len(keep) != len(bs):
        bs[:] = keep
        changed = True
    return changed


def optimize(items):
    ns = [decode(it) for it in items]
    if any(n.t == 'raw' for n in ns):
        return items
    bs = blocks(ns)
    for _ in range(200):
        thread(bs)
        liveness(bs)
        mark(bs)
        preds = {}
        for b in bs:
            for s in b.succ:
                preds.setdefault(id(s), []).append(b)
        changed = False
        ends = {}
        for i, b in enumerate(bs):
            p = preds.get(id(b), [])
            start = ({}, {}, {}, {})
            if len(p) == 1 and id(p[0]) in ends:
                start = ends[id(p[0])]
            c, ends[id(b)] = forward(b, start)
            changed |= c
        liveness(bs)
        for b in bs:
            while coalesce(b):
                changed = True
        liveness(bs)
        for b in bs:
            changed |= dce(b)
        liveness(bs)
        changed |= hoist(bs)
        if not changed:
            break
    out = []
    for b in bs:
        out += [('label', l) for l in b.labels]
        out += [encode(n) for n in b.code]
    return out
