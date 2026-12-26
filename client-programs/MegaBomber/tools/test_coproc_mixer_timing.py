#!/usr/bin/env python3
"""Cycle-exact static verifier for MegaBomber's Coprocessor Mode-3 HSync mixer.

Assembles scanlineMixer/soundMixerCoproc.s with avr-gcc -Wa,-mno-link-relax and
exhaustively traverses EVERY branch path across all 4 phases (0..3) to prove:
  1. Every path hits `sbi SYNC_PORT, SYNC_PIN` at EXACTLY cycle 129.
  2. Every path returns (`ret`) at EXACTLY cycle 176.
  3. Every consecutive `out SPDR, ...` / `in ..., SPDR` gap is >= 18 cycles.
  4. `update_sound_buffer_2` returns at EXACTLY cycle 62.
"""
from pathlib import Path
import re, subprocess, tempfile, sys

R = Path(__file__).resolve().parents[1]
TC = Path('/home/datastream/toolchains/avr-gcc-16.1.0-x64-linux/bin')
GCC = str(TC / 'avr-gcc') if (TC / 'avr-gcc').exists() else 'avr-gcc'
OBJDUMP = str(TC / 'avr-objdump') if (TC / 'avr-objdump').exists() else 'avr-objdump'


def main():
    lut = R / 'scanlineMixer/generated/spiram_adpcm4_music_lut.inc'
    with tempfile.TemporaryDirectory(prefix='mb-coproc-mixer-') as tmp:
        td = Path(tmp)
        inc_flags = ['-I', str(R / 'kernel'), '-I', str(R / 'scanlineMixer')]
        if not lut.exists():
            # Generate the 512B LUT into a temp dir so this test runs standalone even in source-only trees
            gen = td / 'generated'
            gen.mkdir()
            sys.path.insert(0, str(R / 'tools'))
            from build_adpcm4_luts import emit_music
            emit_music(gen / 'spiram_adpcm4_music_lut.inc')
            inc_flags = ['-I', str(R / 'kernel'), '-I', str(td)]

        obj = td / 'soundMixerCoproc.o'
        elf = td / 'soundMixerCoproc.elf'
        subprocess.run(
            [GCC, '-mmcu=atmega644', *inc_flags,
             '-DVIDEO_MODE=3', '-DSCROLLING=0',
             '-DAUDIO_OUT_HSYNC_CYCLES=176', '-DAUDIO_OUT_VSYNC_CYCLES=62',
             '-x', 'assembler-with-cpp', '-Wa,-mno-link-relax',
             '-c', str(R / 'scanlineMixer/soundMixerCoproc.s'), '-o', str(obj)],
            check=True,
        )
        # Provide dummy MbCoprocVsyncService stub for linking
        stub = td / 'stub.S'
        stub.write_text('.global MbCoprocVsyncService\nMbCoprocVsyncService:\n ret\n')
        subprocess.run(
            [GCC, '-mmcu=atmega644', '-nostdlib', '-Wl,-e,update_sound',
             str(obj), str(stub), '-o', str(elf)],
            check=True,
        )
        listing = subprocess.check_output([OBJDUMP, '-dz', str(elf)], text=True)

    # Parse disassembly
    ins = {}
    syms = {}
    for line in listing.splitlines():
        m_sym = re.match(r'^([0-9a-f]+) <([^>]+)>:', line)
        if m_sym:
            syms[m_sym.group(2)] = int(m_sym.group(1), 16)
            continue
        m_ins = re.match(r'^[ \t]*([0-9a-f]+):[ \t]+((?:[0-9a-f]{2} )+)[ \t]*(\w+)[ \t]*(.*)', line)
        if m_ins:
            addr = int(m_ins.group(1), 16)
            size = len(m_ins.group(2).split())
            ins[addr] = (size, m_ins.group(3), m_ins.group(4).strip())

    def target_of(arg):
        return int(re.search(r';\s*0x([0-9a-f]+)', arg).group(1), 16)

    # Known AVR cycle costs for ATmega644
    COST = {
        'lds': 2, 'sts': 2, 'ld': 2, 'st': 2, 'push': 2, 'pop': 2,
        'lpm': 3, 'mul': 2, 'mulsu': 2, 'sbi': 2, 'cbi': 2, 'ijmp': 2, 'jmp': 3,
    }

    def trace_from(start_addr, init_phase=None, init_zl=2):
        # State: (addr, cycles, edges, spdr_cycles, stack, loop_regs)
        # loop_regs is a tuple of (reg, val) for constant ldi/dec/brne pad loops!
        results = set()
        spdr_min_gap = 9999
        todo = [(start_addr, 0, (), (), (), {})]
        while todo:
            addr, cyc, edges, spdrs, stack, regs = todo.pop()
            size, op, arg = ins[addr]
            nxt = addr + size
            if op == 'ret':
                if stack:
                    todo.append((stack[-1], cyc + 4, edges, spdrs, stack[:-1], regs))
                else:
                    results.add((edges, cyc + 4))
                continue
            if op == 'rcall':
                todo.append((target_of(arg), cyc + 3, edges, spdrs, stack + (nxt,), dict(regs)))
                continue
            if op in ('rjmp', 'jmp'):
                c = 2 if op == 'rjmp' else 3
                todo.append((target_of(arg), cyc + c, edges, spdrs, stack, regs))
                continue
            if op == 'ijmp':
                # Dispatch to cp_phase_table + phase*4 bytes (jmp is 4 bytes)
                assert init_phase is not None
                tbl = syms['cp_phase_table']
                todo.append((tbl + init_phase * 4, cyc + 2, edges, spdrs, stack, regs))
                continue
            if op == 'ldi':
                r, v = [x.strip() for x in arg.split(',', 1)]
                v_num = int(v.split(';')[0].strip(), 0)
                nr = dict(regs); nr[r] = v_num
                todo.append((nxt, cyc + 1, edges, spdrs, stack, nr))
                continue
            if op == 'dec':
                r = arg.split(';')[0].strip()
                nr = dict(regs)
                if r in nr:
                    nr[r] = (nr[r] - 1) & 0xFF
                    nr['_Z'] = (nr[r] == 0)
                else:
                    nr.pop('_Z', None)
                todo.append((nxt, cyc + 1, edges, spdrs, stack, nr))
                continue
            if op in ('breq', 'brne', 'brlo', 'brcs', 'brcc', 'brpl', 'brvc'):
                tgt = target_of(arg)
                if op == 'brne' and '_Z' in regs:
                    nr = dict(regs); z = nr.pop('_Z')
                    if not z:
                        todo.append((tgt, cyc + 2, edges, spdrs, stack, nr))
                    else:
                        todo.append((nxt, cyc + 1, edges, spdrs, stack, nr))
                else:
                    nr = dict(regs); nr.pop('_Z', None)
                    todo.append((tgt, cyc + 2, edges, spdrs, stack, nr))
                    todo.append((nxt, cyc + 1, edges, spdrs, stack, dict(nr)))
                continue
            if op in ('sbrc', 'sbrs'):
                skip = nxt + ins[nxt][0]
                skip_cost = 1 + (ins[nxt][0] // 2)
                if arg.startswith('r30,'):
                    bit = int(arg.split(',')[1].split(';')[0])
                    is_set = bool(init_zl & (1 << bit))
                    take_skip = (not is_set) if op == 'sbrc' else is_set
                    if take_skip:
                        todo.append((skip, cyc + skip_cost, edges, spdrs, stack, regs))
                    else:
                        todo.append((nxt, cyc + 1, edges, spdrs, stack, regs))
                else:
                    todo.append((skip, cyc + skip_cost, edges, spdrs, stack, dict(regs)))
                    todo.append((nxt, cyc + 1, edges, spdrs, stack, dict(regs)))
                continue
            new_edges = edges
            new_spdrs = spdrs
            if op == 'sbi' and '0x05' in arg and ', 0' in arg:  # PORTB=0x05, PB0=SYNC_PIN
                new_edges = edges + (cyc + 2,)
            if op == 'out' and '0x2e' in arg:  # out SPDR starts a 16-cycle SPI transfer
                at = cyc + 1
                if spdrs:
                    gap = at - spdrs[-1]
                    if gap < spdr_min_gap:
                        spdr_min_gap = gap
                new_spdrs = spdrs + (at,)
            elif op == 'in' and '0x2e' in arg:  # in SPDR reads completed transfer (must be >=18 after last out)
                at = cyc + 1
                if spdrs:
                    gap = at - spdrs[-1]
                    if gap < spdr_min_gap:
                        spdr_min_gap = gap
                new_spdrs = ()  # transfer finished; next out SPDR may start immediately
            nr = dict(regs); nr.pop('_Z', None)
            # Clear reg if modified by other ops
            if op in ('in', 'lds', 'ld', 'mov', 'add', 'sub', 'subi', 'andi', 'inc', 'clr', 'swap', 'lsl', 'asr'):
                dst = arg.split(',')[0].strip()
                nr.pop(dst, None)
            todo.append((nxt, cyc + COST.get(op, 1), new_edges, new_spdrs, stack, nr))
        return results, spdr_min_gap

    # Check update_sound_buffer_2
    r_eq, _ = trace_from(syms['update_sound_buffer_2'])
    assert r_eq == {((), 62)}, f'update_sound_buffer_2 bad timing: {r_eq}'

    # Check all 4 phases on normal HSync (ZL=2)
    worst_gap = 9999
    all_ok = True
    for ph in range(4):
        res, gap = trace_from(syms['update_sound'], init_phase=ph, init_zl=2)
        print(f'Phase {ph}: paths={sorted(res)} min_spdr_gap={gap}')
        if res != {((129,), 176)}:
            all_ok = False
        if gap < worst_gap:
            worst_gap = gap
    assert all_ok, 'Phase timing mismatch (expected exact ((129,), 176) on all phases)'
    assert worst_gap >= 18, f'SPDR gap too narrow: {worst_gap} < 18'
    print(f'PASS: soundMixerCoproc.s exact 129-cycle sync edge, 176-cycle total, min SPDR gap={worst_gap} cyc, VSync stub=62 cyc')


if __name__ == '__main__':
    main()
