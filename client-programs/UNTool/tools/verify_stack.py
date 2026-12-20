#!/usr/bin/env python3
"""Fail an Uzebox build when the deepest call chain can overrun SRAM.

verify_sram.py only checks that static data leaves some RAM free. This walks
the linked program's call graph (from avr-objdump) and adds every function's
pushes, local frame and return address along the deepest path from main,
plus the deepest interrupt handler, which can fire at any depth.

Stack per function is read from its prologue:
  * explicit "push rN" (and "rcall .+0", which allocates two bytes);
  * a local frame made by "sbiw/subi r28, N" and then written to the stack
    pointer (Y used as an ordinary register is not a frame), before it is
    written; or
  * a jump into __prologue_saves__+OFFSET, where r26:r27 hold the frame and
    the entry offset says how many of its 18 pushes run.
Tail calls and branches to another symbol (jmp/rjmp/brXX, as in the kernel's
assembly interrupt, whose labels objdump lists as separate symbols) reuse the
caller's frame; a branch loop is not recursion. A jump to address 0 is a
restart and never returns.

Indirect calls (icall/eicall) are resolved through the pointer variable they
load: a function address (a "ldi rN,lo / ldi rN+1,hi" pair naming a function
entry) stored into that variable, directly or by passing it to a setter that
stores its first argument there (SetUserPostVsyncCallback). A call whose
pointer is not a variable is charged the functions callers pass to it as
arguments (a status or progress callback); one that cannot be traced at all
is charged every function whose address the program takes, including
addresses stored in initialised data. avr-libc's fputc calls
a stream's put function only for real streams; with no fdevopen in the
program every stream is a sprintf string, so that call is never made.
Call recursion is reported and fails the check.
"""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
from functools import lru_cache

FUNC = re.compile(r"^([0-9a-f]+) <([^>]+)>:$")
INSN = re.compile(r"^\s*([0-9a-f]+):\t(?:[0-9a-f]{2} )+\s*\t(\S+)\s*(.*)$")
TARGET = re.compile(r"<([^>+]+)(?:\+0x([0-9a-f]+))?>")
LDI = re.compile(r"^r(\d+), 0x([0-9A-Fa-f]+)")
STATIC = {".data", ".bss", ".noinit"}
SAVES = "__prologue_saves__"
# A jump or call to address 0 restarts the program; it never returns.
RESET = {"__vectors", "__bad_interrupt", "__ctors_end", "__init"}


def disassemble(objdump: str, elf: str) -> dict:
    funcs: dict = {}
    cur = None
    text = subprocess.check_output([objdump, "-d", elf], text=True)
    for line in text.splitlines():
        m = FUNC.match(line)
        if m:
            cur = {"name": m.group(2), "addr": int(m.group(1), 16), "insns": []}
            funcs[cur["name"]] = cur
            continue
        m = INSN.match(line)
        if m and cur is not None:
            cur["insns"].append((m.group(2), m.group(3)))
    return funcs


WRITES = {"ldi", "lds", "mov", "movw", "add", "adc", "sub", "subi", "sbc", "sbci", "and",
          "andi", "or", "ori", "eor", "com", "neg", "inc", "dec", "lsl", "lsr", "ror", "rol",
          "asr", "swap", "ld", "ldd", "lpm", "elpm", "in", "pop", "clr", "ser", "bld",
          "adiw", "sbiw", "mul", "muls", "mulsu", "fmul"}
CLOBBERED = set(range(18, 28)) | {0, 30, 31}


def base_name(name: str) -> str:
    """GCC clones (f.constprop.3, f.lto_priv.1) share their source's arguments."""
    return name.split(".")[0]


def symbol(args: str):
    m = TARGET.search(args)
    return m.group(1) if m else None


def analyse(f: dict, entries: dict, taken: set, flow: dict) -> None:
    """Stack cost and call edges of one function, plus pointer flow facts:
    flow["var"][SYM] (functions stored in SYM), flow["arg"][F] (functions
    passed to F in r24:r25), flow["forward"][F] (functions that pass their own
    first argument on to F), flow["param"][F] (variables F stores its first
    argument into) and f["sites"] (the variable each icall loads, or None)."""
    pushes = frame = 0
    calls, tails = set(), set()
    sites: list = []
    sp_written = False
    pending = 0  # "sbiw/subi r28" seen; a frame only once SP is written from Y
    regs: dict = {}
    ptr: dict = {}  # register -> ("func", name) | ("var", symbol)
    name = f["name"]
    r24_written = False
    last_ldi = None
    for op, args in f["insns"]:
        dest = re.match(r"r(\d+)", args)
        dest = int(dest.group(1)) if dest else None
        m = LDI.match(args) if op == "ldi" else None
        if op in ("sts",):
            src = re.search(r", r(\d+)", args)
            var = symbol(args)
            if src and var:
                held = ptr.get(int(src.group(1)))
                if held and held[0] == "func":
                    flow["var"].setdefault(var, set()).add(held[1])
                elif int(src.group(1)) == 24 and not r24_written:
                    flow["param"].setdefault(name, set()).add(var)
        if op in ("adiw", "sbiw") and re.search(r", 0x00\b", args):
            pass  # "sbiw r30, 0" only tests the pointer for zero
        elif op in WRITES and dest is not None:
            if dest == 24 or (op in ("movw", "adiw", "sbiw") and dest == 24):
                r24_written = True
            ptr.pop(dest, None)
            if op in ("movw", "adiw", "sbiw", "mul", "muls", "mulsu", "fmul"):
                ptr.pop(dest + 1, None)
        if m:
            reg, value = int(m.group(1)), int(m.group(2), 16)
            regs[reg] = value
            if last_ldi and last_ldi[0] + 1 == reg:  # lo/hi pair: maybe pm(func)
                target = entries.get((value << 8 | last_ldi[1]) * 2)
                if target:
                    taken.add(target)
                    ptr[reg - 1] = ptr[reg] = ("func", target)
            last_ldi = (reg, value)
        else:
            last_ldi = None
        if op == "lds" and dest is not None and symbol(args):
            ptr[dest] = ("var", symbol(args))
        elif op == "movw" and dest is not None:
            src = re.search(r", r(\d+)", args)
            if src:
                for k in (0, 1):
                    if int(src.group(1)) + k in ptr:
                        ptr[dest + k] = ptr[int(src.group(1)) + k]
        elif op == "mov" and dest is not None:
            src = re.search(r", r(\d+)", args)
            if src and int(src.group(1)) in ptr:
                ptr[dest] = ptr[int(src.group(1))]
        if op == "push" and not sp_written:
            pushes += 1
        elif op == "rcall" and args.startswith(".+0") and not sp_written:
            pushes += 2
        elif op in ("sbiw", "subi") and args.startswith("r28,") and not sp_written and pending == 0:
            value = int(args.split(",")[1].split(";")[0], 0)
            if op == "subi":
                value &= 0xFF
                if value >= 0x80:  # subi r28,-N releases a frame
                    value = 0
            pending = value
        elif op == "out" and args.startswith(("0x3d", "0x3e")):
            if not sp_written:
                frame = pending  # Y arithmetic with no SP write is not a frame
            sp_written = True
        elif op in ("icall", "eicall"):
            held = ptr.get(30) or ptr.get(31)
            sites.append(held)
        m = TARGET.search(args)
        branch = op in ("jmp", "rjmp") or (op.startswith("br") and op != "break")
        if op in ("call", "rcall", "icall", "eicall"):
            if m and op in ("call", "rcall"):
                held = ptr.get(24)
                if held and held[0] == "func":
                    flow["arg"].setdefault(m.group(1), set()).add(held[1])
                elif not r24_written:  # passes its own first argument on
                    flow["forward"].setdefault(m.group(1), set()).add(name)
                for reg in (24, 22, 20, 18, 16, 14):  # avr-gcc argument registers
                    held = ptr.get(reg)
                    if held and held[0] == "func":
                        flow["callback"].setdefault(m.group(1), set()).add(held[1])
            for reg in CLOBBERED:
                ptr.pop(reg, None)
        if not m or not (op in ("call", "rcall") or branch):
            continue
        target, offset = m.group(1), int(m.group(2) or "0", 16)
        if target == SAVES and op in ("jmp", "rjmp"):
            pushes += 18 - offset // 2
            frame = regs.get(27, 0) << 8 | regs.get(26, 0)
            sp_written = True
            calls.add(SAVES)
            continue
        if target == name or target in RESET:
            continue
        (calls if op in ("call", "rcall") else tails).add(target)
    if name == SAVES:
        pushes = frame = 0  # charged to the function that jumps in
    f.update(own=pushes + frame, calls=calls, tails=tails, sites=sites)


def data_pointers(objcopy: str, elf: str, entries: dict) -> set:
    """Function addresses stored as initialised 16-bit words in .data."""
    try:
        raw = subprocess.check_output([objcopy, "-O", "binary", "-j", ".data", elf, "/dev/stdout"])
    except (OSError, subprocess.CalledProcessError):
        return set()
    words = {raw[i] | raw[i + 1] << 8 for i in range(0, len(raw) - 1)}
    return {entries[w * 2] for w in words if w * 2 in entries}


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("elf")
    ap.add_argument("--sram", type=int, default=4096)
    ap.add_argument("--margin", type=int, default=64,
                    help="bytes that must stay free at the deepest point")
    ap.add_argument("--root", default="main")
    ap.add_argument("--objdump", default="avr-objdump")
    ap.add_argument("--objcopy", default="avr-objcopy")
    ap.add_argument("--avr-size", default="avr-size")
    ap.add_argument("--report", action="store_true", help="print the deepest paths")
    ap.add_argument("--warn-only", action="store_true",
                    help="report a failure as a warning (known over-budget tool)")
    args = ap.parse_args()

    funcs = disassemble(args.objdump, args.elf)
    entries = {f["addr"]: n for n, f in funcs.items() if not n.startswith(("__vector", "."))}
    taken: set = set()
    flow: dict = {"var": {}, "arg": {}, "param": {}, "callback": {}, "forward": {}}
    for f in funcs.values():
        analyse(f, entries, taken, flow)
    # Wrappers such as VideoSyncSetCallback(f) -> SetUserPostVsyncCallback(f):
    # what a wrapper receives, its callee receives too.
    changed = True
    while changed:
        changed = False
        for callee, wrappers in flow["forward"].items():
            have = flow["arg"].setdefault(callee, set())
            for w in wrappers:
                new = flow["arg"].get(w, set()) - have
                if new:
                    have |= new
                    changed = True
    for setter, variables in flow["param"].items():
        for var in variables:
            flow["var"].setdefault(var, set()).update(flow["arg"].get(setter, ()))
    taken |= data_pointers(args.objcopy, args.elf, entries)
    # Calling main, or the kernel's Initialize that calls it, through a pointer
    # would be a restart. A flash string address can equal Initialize's word
    # address and pass for pm(Initialize) in an ldi pair.
    taken -= RESET | {"main", "Initialize"}
    string_stdio = "fdevopen" not in funcs
    unresolved: set = set()
    callbacks: dict = {}
    for callee, targets in flow["callback"].items():
        callbacks.setdefault(base_name(callee), set()).update(targets)

    def indirect_targets(f: dict) -> set:
        if string_stdio and f["name"] == "fputc":
            return set()
        out: set = set()
        for held in f["sites"]:
            if held and held[0] == "func":
                out.add(held[1])
            elif held and held[0] == "var":
                out |= flow["var"].get(held[1], set())
            elif base_name(f["name"]) in callbacks:
                out |= callbacks[base_name(f["name"])]  # a function passed in as an argument
            else:
                unresolved.add(f["name"])
                out |= taken
        return out

    recursion: set = set()
    active: list = []

    @lru_cache(maxsize=None)
    def depth(name: str) -> tuple:
        f = funcs.get(name)
        if f is None:
            return 0, (name + "?",)
        edges = [(c, 2) for c in f["calls"]] + [(t, 0) for t in f["tails"]]
        edges += [(t, 2) for t in indirect_targets(f)]
        best = (0, ())
        active.append(name)
        for callee, extra in edges:
            if callee in active:
                if extra:
                    recursion.add(" > ".join(active[active.index(callee):] + [callee]))
                continue
            d, path = depth(callee)
            if d + extra > best[0]:
                best = (d + extra, path)
        active.pop()
        return f["own"] + best[0], (f"{name}({f['own']})",) + best[1]

    if args.root not in funcs:
        print(f"verify_stack: {args.root} not found in {args.elf}", file=sys.stderr)
        return 1
    main_depth, main_path = depth(args.root)
    vectors = [n for n in funcs if re.fullmatch(r"__vector_\d+", n)]
    isr_depth, isr_path = max((depth(v) for v in vectors), default=(0, ()))
    isr_depth += 2  # hardware-pushed return address

    report = subprocess.check_output([args.avr_size, "-A", args.elf], text=True)
    static = sum(int(m.group(2)) for m in re.finditer(r"^\s*(\.\S+)\s+(\d+)", report, re.M)
                 if m.group(1) in STATIC)
    free = args.sram - static
    need = main_depth + isr_depth
    ok = need + args.margin <= free and not recursion
    print(f"{args.elf}: static {static} B, stack free {free} B, deepest {main_depth} B "
          f"+ interrupt {isr_depth} B = {need} B, headroom {free - need} B "
          f"({'OK' if ok else 'FAIL'}; margin {args.margin} B)")
    if args.report or not ok:
        print("  deepest: " + " > ".join(main_path))
        print("  interrupt: " + " > ".join(isr_path))
    if args.report and unresolved:
        print("  untraced pointer calls in: " + ", ".join(sorted(unresolved)))
    for r in sorted(recursion)[:5]:
        print("  recursion: " + r)
    if not ok and args.warn_only:
        print("  WARNING: known stack overrun, not yet fixed; build continues")
        return 0
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
