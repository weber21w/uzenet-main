#!/usr/bin/env python3
"""Exhaustive DFS AVR cycle verifier for soundMixerPce.s on assembled object code."""
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
KERNEL_DIR = Path(os.environ.get("KERNEL_DIR", str(ROOT / "kernel" if (ROOT / "kernel/defines.h").exists() else ROOT.parent.parent / "kernel")))
OBJ  = Path("/tmp/uzesweeper_soundMixerPce.o")
ELF  = Path("/tmp/uzesweeper_soundMixerPce.elf")

# Assemble & link soundMixerPce.s with exact game flags so all relocations resolve
cmd = [
    "avr-gcc", "-mmcu=atmega644", "-DF_CPU=28636360UL",
    "-DVIDEO_MODE=3", "-DSOUND_MIXER=3", "-DNO_CHANNELS=1",
    "-DCUSTOM_SOUND_MIXER=1", "-DAUDIO_OUT_HSYNC_CYCLES=224",
    "-DAUDIO_OUT_VSYNC_CYCLES=62", "-DRAM_TILES_COUNT=9", "-DMAX_SPRITES=2",
    "-I", str(ROOT / "kernel"), "-I", str(KERNEL_DIR),
    "-I", str(ROOT / "pce_audio"),
    "-x", "assembler-with-cpp", "-c",
    str(ROOT / "pce_audio" / "soundMixerPce.s"), "-o", str(OBJ),
]
subprocess.run(cmd, check=True)
stub = Path("/tmp/uzesweeper_pce_stub.c")
stub.write_text("unsigned char pce_brr_ring[396]; unsigned char uart_rx_buf[64],uart_tx_buf[16],uart_rx_head,uart_tx_head,uart_tx_tail; void PceAudioCoprocVsync(void){} extern void update_sound(void); int main(void){ update_sound(); return 0; }\n")
subprocess.run(["avr-gcc", "-mmcu=atmega644", "-Os", str(stub), str(OBJ), "-o", str(ELF)], check=True)
dis = subprocess.check_output(["avr-objdump", "-dz", str(ELF)], text=True)

# Parse disassembly of update_sound
insns = {}   # addr -> (size_bytes, mnem, args, next_addr)
addrs = []
in_fn = False
for line in dis.splitlines():
    m_sym = re.match(r"^[0-9a-f]+ <([^>]+)>:", line)
    if m_sym:
        in_fn = (m_sym.group(1) in ("update_sound",) or m_sym.group(1).startswith(".L"))
        continue
    if not in_fn:
        continue
    m = re.match(r"^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}\s)+)\s+(\S+)(?:\s+(.*))?$", line)
    if not m:
        continue
    addr = int(m.group(1), 16)
    nbytes = len(m.group(2).split())
    mnem = m.group(3)
    args = (m.group(4) or "").split(";")[0].strip()
    insns[addr] = (nbytes, mnem, args, addr + nbytes)
    addrs.append(addr)

start_addr = addrs[0]
print(f"Parsed {len(insns)} instructions starting at 0x{start_addr:x}")

CY1 = {"mov","movw","add","adc","sub","subi","sbc","sbci","and","andi","or","ori","eor",
       "clr","tst","inc","dec","neg","lsr","asr","ror","rol","lsl","swap","bst","bld",
       "cp","cpc","cpi","ldi","nop","in","out","sec","clc"}
CY2 = {"push","pop","lds","sts","ld","st","sbi","cbi","mul","muls","mulsu","rjmp"}
CY3 = {"lpm"}
BRANCHES = {"breq","brne","brcs","brcc","brmi","brpl","brsh","brlo"}

def parse_target(args):
    m = re.search(r"\.\+?(-?\d+)", args)
    return int(m.group(1)) if m else None

# Simulate exact cycle DFS for Mode 0 (mode=0) and Mode 1 (mode=1) separately!
def run_dfs(zl_val, mode):
    eq_cycles = set()
    hs_cycles = set()
    ocr_cycles = set()
    ret_cycles = set()
    mode_branch_pc = None
    mode2_branch_pc = None
    # Locate the first `sbrc r16, 0` (Mode 1 dispatch) and first `sbrc r16, 1` (Mode 2 dispatch)
    for a in addrs:
        if mode_branch_pc is None and insns[a][1] == "sbrc" and insns[a][2] == "r16, 0":
            mode_branch_pc = a
        elif mode2_branch_pc is None and insns[a][1] == "sbrc" and insns[a][2] == "r16, 1":
            mode2_branch_pc = a
    assert mode_branch_pc is not None and mode2_branch_pc is not None

    def dfs(pc, cy, ldi_regs, visited_edges, call_stack):
        while True:
            nbytes, mnem, args, nxt = insns[pc]
            if mnem == "ret":
                cy += 4
                if call_stack:
                    pc = call_stack[-1]
                    call_stack = call_stack[:-1]
                    continue
                ret_cycles.add(cy)
                return
            if mnem == "rcall":
                rel = parse_target(args)
                tgt = nxt + rel
                call_stack = call_stack + (nxt,)
                cy += 3; pc = tgt; continue
            if mnem == "rjmp":
                rel = parse_target(args)
                tgt = nxt + rel
                if tgt == nxt:
                    cy += 2; pc = nxt; continue
                pc = tgt; cy += 2; continue
            if mnem == "ldi":
                reg, val = [x.strip() for x in args.split(",")]
                ldi_regs = dict(ldi_regs)
                ldi_regs[reg] = int(val, 0)
                cy += 1; pc = nxt; continue
            if mnem == "dec":
                reg = args.strip()
                if reg in ldi_regs and ldi_regs[reg] > 0:
                    _, mn2, ag2, nx2 = insns[nxt]
                    if mn2 == "brne" and (nx2 + parse_target(ag2)) == pc:
                        n = ldi_regs[reg]
                        cy += 3 * n - 1
                        ldi_regs = dict(ldi_regs); ldi_regs[reg] = 0
                        pc = nx2; continue
                cy += 1; pc = nxt; continue
            if mnem in ("sbrc", "sbrs"):
                reg, bit_s = [x.strip() for x in args.split(",")]
                bit = int(bit_s, 0)
                n_next, mn_next, ag_next, nx_next = insns[nxt]
                skip_words = n_next // 2
                if pc == mode_branch_pc:
                    skip = ((mode & 1) == 0)
                    if skip:
                        cy += 1 + skip_words; pc = nx_next
                    else:
                        cy += 1; pc = nxt
                    continue
                if pc == mode2_branch_pc:
                    skip = ((mode & 2) == 0)
                    if skip:
                        cy += 1 + skip_words; pc = nx_next
                    else:
                        cy += 1; pc = nxt
                    continue
                if reg == "r18":
                    val = (zl_val >> bit) & 1
                    if mnem == "sbrc" and bit == 0: eq_cycles.add(cy)
                    if mnem == "sbrc" and bit == 1: hs_cycles.add(cy)
                    skip = (val == 0) if mnem == "sbrc" else (val == 1)
                    if skip:
                        cy += 1 + skip_words; pc = nx_next
                    else:
                        cy += 1; pc = nxt
                    continue
                dfs(nx_next, cy + 1 + skip_words, ldi_regs, visited_edges, call_stack)
                cy += 1; pc = nxt; continue
            if mnem in BRANCHES:
                tgt = nxt + parse_target(args)
                edge = (pc, tgt, call_stack)
                if edge in visited_edges:
                    raise RuntimeError(f"Unexpected loop at 0x{pc:x}")
                ve2 = visited_edges | {edge}
                dfs(tgt, cy + 2, ldi_regs, ve2, call_stack)
                cy += 1; pc = nxt; continue
            if mnem == "sts":
                if "0x00b3" in args.lower():
                    ocr_cycles.add(cy)
                cy += 2; pc = nxt; continue
            if mnem in CY1: cy += 1
            elif mnem in CY2: cy += 2
            elif mnem in CY3: cy += 3
            else:
                raise RuntimeError(f"Unhandled insn at 0x{pc:x}: {mnem} {args}")
            pc = nxt

    dfs(start_addr, 0, {}, set(), ())
    return eq_cycles, hs_cycles, ocr_cycles, ret_cycles

for mode, zl, exp_eq, exp_hs, exp_ocr, exp_ret, label in [
    (0, 2,  {59}, {126}, {209}, {224}, "Mode0 HSYNC(ZL=2)"),
    (0, 1,  {59}, {127}, {209}, {224}, "Mode0 PreEQ(ZL=1)"),
    (0, 4,  {59}, {126}, {208}, {223}, "Mode0 SyncEQ(ZL=4)"),
    (1, 2,  {59}, {126}, {129}, {224}, "Mode1 HSYNC(ZL=2)"),
    (1, 1,  {59}, {127}, {129}, {224}, "Mode1 PreEQ(ZL=1)"),
    (1, 4,  {59}, {126}, {128}, {223}, "Mode1 SyncEQ(ZL=4)"),
    (2, 2,  {59}, {126}, {209}, {224}, "Mode2 HSYNC(ZL=2)"),
    (2, 1,  {59}, {127}, {209}, {224}, "Mode2 PreEQ(ZL=1)"),
    (2, 4,  {59}, {126}, {208}, {223}, "Mode2 SyncEQ(ZL=4)"),
]:
    eq, hs, ocr, ret = run_dfs(zl, mode)
    print(f"{label:20s}: EQ={sorted(eq)} HSYNC={sorted(hs)} OCR2A={sorted(ocr)} RET={sorted(ret)}")
    assert eq == exp_eq, f"{label} EQ mismatch: {eq} != {exp_eq}"
    assert hs == exp_hs, f"{label} HS mismatch: {hs} != {exp_hs}"
    assert ocr == exp_ocr, f"{label} OCR2A mismatch: {ocr} != {exp_ocr}"
    assert ret == exp_ret, f"{label} RET mismatch: {ret} != {exp_ret}"
print("PASS: ALL Mode 0, Mode 1, and Mode 2 paths through soundMixerPce.s verified cycle-exact!")
