#!/usr/bin/env python3
"""Check linked AVR instructions: UART paths, mixer budgets/edges, masked windows."""
import re
import subprocess
import sys

dump = subprocess.check_output(['avr-objdump', '-d', sys.argv[1]], text=True)
code, symbols = {}, {}
for line in dump.splitlines():
    m = re.match(r'^([0-9a-f]+) <([^>]+)>:', line)
    if m:
        symbols[m[2]] = int(m[1], 16)
    m = re.match(r'^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*([a-z]+)\s*(.*)', line)
    if m:
        addr, raw, op, args = m.groups()
        code[int(addr, 16)] = (len(raw.split()), op, args)

def target(args):
    return int(re.search(r'(?:;\s*)?0x([0-9a-f]+)\s*<', args)[1], 16)

# Execute the constant-phase mixer, replacing its independently checked UART
# subroutine by its full RCALL + service + RET cost.
def mixer(phase):
    pc = symbols['update_sound']; regs = {'r30': phase}; zero = False
    cycles = 0; edges = []
    for _ in range(2000):
        size, op, args = code[pc]; nxt = pc + size
        fields = args.split(';')[0].strip().split(', ')
        if op == 'push' or op == 'pop': cycles += 2
        elif op == 'mov': regs[fields[0]] = regs[fields[1]]; cycles += 1
        elif op == 'ldi': regs[fields[0]] = int(fields[1], 0); cycles += 1
        elif op == 'dec':
            regs[fields[0]] = (regs[fields[0]] - 1) & 255
            zero = regs[fields[0]] == 0; cycles += 1
        elif op == 'brne':
            cycles += 1 if zero else 2
            if not zero: nxt = target(args)
        elif op in ('sbrc', 'sbrs'):
            bit = bool(regs[fields[0]] & (1 << int(fields[1])))
            skip = bit if op == 'sbrs' else not bit
            cycles += 1
            if skip:
                skipped = code[nxt][0]; nxt += skipped; cycles += skipped // 2
        elif op == 'sbi': cycles += 2; edges.append(cycles)
        elif op == 'rjmp': cycles += 2; nxt = target(args)
        elif op in ('rcall', 'call'):
            assert target(args) == symbols['uart_fast_begin'], args
            cycles += (3 if op == 'rcall' else 4) + 66 + 4
        elif op == 'nop': cycles += 1
        elif op == 'ret': return cycles + 4, edges
        else: raise AssertionError((op, args))
        pc = nxt
    raise AssertionError('mixer loop did not terminate')

# Enumerate UART control-flow alternatives. Only its delay loop has a back
# edge; derive its cost from the actual LDI/DEC/BRNE instructions.
def uart_paths():
    start, end = symbols['uart_fast_begin'], symbols['uart_fast_end']
    costs = set(); paths = [(start, 0)]
    one = {'andi','or','ldi','clr','eor','add','adc','inc','cp','mov','subi','sbci','nop'}
    while paths:
        pc, total = paths.pop()
        if pc == end: costs.add(total); continue
        size, op, args = code[pc]; nxt = pc + size
        assert total < 100, (hex(pc), total)
        if op == 'ldi' and code[nxt][1] == 'dec' and code[nxt + 2][1] == 'brne':
            assert target(code[nxt + 2][2]) == nxt
            n = int(args.split(';')[0].split(',')[1], 0)
            paths.append((nxt + 4, total + 3*n)); continue
        if op in ('sbrc', 'sbrs'):
            paths += [(nxt, total+1), (nxt+code[nxt][0], total+1+code[nxt][0]//2)]
        elif op in ('breq','brne'):
            paths += [(nxt,total+1),(target(args),total+2)]
        elif op == 'rjmp': paths.append((target(args),total+2))
        else:
            cost = 1 if op in one else 2 if op in ('lds','sts','st','ld') else 3 if op == 'lpm' else None
            assert cost is not None, (op,args)
            paths.append((nxt,total+cost))
    return costs

assert uart_paths() == {66}, uart_paths()
body, edges = mixer(2)
assert body == 208, (body, 'must match AUDIO_OUT_HSYNC_CYCLES')
# Edge timestamps: 1 LDI + 2 alignment + 4 CALL between pin writes.
assert edges == [136 - 7], edges
# Equalization path: 1 BRTC (not taken) + 1 LDI + 4 CALL.
assert mixer(1)[1] == [68 - 6], mixer(1)
assert mixer(4)[1] == []

window = symbols['video_sync_window']
ins = [code[a] for a in sorted(code) if window <= a <= window+34]
assert [x[1] for x in ins] == ['lds','lds','cp','breq','lds','cpi','brne','lds','lds','cpi','brne','cli','ret'], ins
assert '0x01' in ins[5][2] and '0x01' in ins[9][2]
assert '0x0084' in ins[7][2] and '0x0085' in ins[8][2]
for name, limit in [('VideoSyncSetRendering',10),('VideoSyncSetCallback',18)]:
    pc = symbols[name]; masked = 1 + 4  # CLI and return from checked window
    size, op, args = code[pc]
    assert op in ('rcall','call') and target(args) == window
    pc += size
    while True:
        size, op, args = code[pc]
        if op == 'sei': masked += 1; break
        if op == 'sts': masked += 2
        elif op in ('call','rcall'):
            assert target(args) == symbols['SetUserPostVsyncCallback']
            cb = symbols['SetUserPostVsyncCallback']
            assert [code[cb][1],code[cb+4][1],code[cb+8][1]] == ['sts','sts','ret']
            masked += (4 if op == 'call' else 3) + 8
        else: raise AssertionError((name,op,args))
        pc += size
    assert masked <= limit < 1440, (name, masked)
    print(f'{name}: {masked} cycles masked, after fresh HSYNC and TCNT1=256..511')
print('PASS: all UART paths=66 cycles; mixer=208; sync widths=68/136 cycles')

# This CALL must retain its four-cycle encoding despite --relax.
entries=[x for x in code.values() if x[1] in ('call','rcall') and '<sub_video_mode80>' in x[2]]
assert len(entries)==1 and entries[0][1]=='call', entries

# Every reachable runtime CLI must be preceded by the state-preserving gate.
# Startup enters already masked; libc _exit is unreachable from infinite main.
addresses=sorted(code)
for i,addr in enumerate(addresses):
    if code[addr][1]!='cli' or addr in (next(a for a in addresses if a>=window and code[a][1]=='cli'),symbols.get('_exit')):
        continue
    prev=code[addresses[i-1]]
    assert prev[1] in ('call','rcall') and target(prev[2])==symbols['VideoSyncFence'], (hex(addr),prev)
    # Live non-startup paths must re-enable within a straight-line tiny block.
    if symbols.get('wdt_init',-1)<=addr<symbols.get('Initialize',-1): continue
    if addr==symbols.get('Initialize',-1)+4: continue
    pc=addr+2; masked=1
    for _ in range(12):
        size,op,args=code[pc]
        if op=='sei' or (op=='out' and args.startswith('0x3f,')):
            masked+=1; break
        assert op in ('out','sbi','in','st','sts'), (hex(addr),op,args)
        masked+=2 if op in ('sbi','st','sts') else 1;pc+=size
    else: raise AssertionError(('unbounded mask',hex(addr)))
    assert masked<1440
# Shared helper offset entry ABI is the first eighteen two-byte instructions.
for name,op in [('__prologue_saves__','push'),('__epilogue_restores__','ldd')]:
    begin=symbols[name]
    assert all(code[begin+2*i][1]==op for i in range(18)), name
print('PASS: runtime/compiler CLI sites gated; GCC frame-entry offsets retained')
