#!/usr/bin/env python3
"""Check linked UART/mixer paths and sync CALLs; --inline checks the four-channel mixer."""
import re
import subprocess
import sys

flow = '--flow' in sys.argv[2:]
uart_cycles = 82 if flow else 66
assert not flow or '--inline' in sys.argv[2:]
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
            cycles += (3 if op == 'rcall' else 4) + uart_cycles + 4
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
    one = {'andi','and','or','ldi','clr','eor','add','adc','inc','cp','mov','sub','subi','sbci','nop'}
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
        elif op in ('breq','brne','brcs'):
            paths += [(nxt,total+1),(target(args),total+2)]
        elif op == 'rjmp': paths.append((target(args),total+2))
        else:
            cost = 1 if op in one else 2 if op in ('lds','sts','st','ld','cbi') else 3 if op == 'lpm' else None
            assert cost is not None, (op,args)
            paths.append((nxt,total+cost))
    return costs

def inline_mixer(phase):
    # Enumerate both data-dependent noise/clip branches. Phase bits alone are
    # fixed. The inline UART region is replaced by its independently verified
    # 66-cycle cost. Every possible mixer path must meet the same budget.
    paths=[(symbols['update_sound'],0,())];results=set()
    one={'mov','movw','ldi','add','adc','sub','subi','sbc','sbci','lsr','ror',
         'eor','or','andi','cpi','cp','cpc','clc','neg','bst','bld','nop'}
    while paths:
        pc,total,edges=paths.pop()
        assert total<500,(hex(pc),total)
        if pc==symbols['uart_fast_begin']:
            paths.append((symbols['uart_fast_end'],total+uart_cycles,edges));continue
        size,op,args=code[pc];nxt=pc+size
        if op=='ret':results.add((total+4,edges));continue
        if op in ('sbrc','sbrs'):
            reg,bit=args.split(';')[0].strip().split(', ')
            choices=(bool(phase&(1<<int(bit))),) if reg=='r18' else (False,True)
            for value in choices:
                skip=value if op=='sbrs' else not value
                paths.append((nxt+code[nxt][0] if skip else nxt,
                              total+1+(code[nxt][0]//2 if skip else 0),edges))
        elif op.startswith('br'):
            paths.extend(((nxt,total+1,edges),(target(args),total+2,edges)))
        elif op=='rjmp':paths.append((target(args),total+2,edges))
        elif op=='sbi':paths.append((nxt,total+2,edges+(total+2,)))
        else:
            cost=1 if op in one else 2 if op in ('lds','sts','push','pop','mulsu') else 3 if op=='lpm' else None
            assert cost is not None,(op,args)
            paths.append((nxt,total+cost,edges))
    return results

assert uart_paths() == {uart_cycles}, uart_paths()
if flow:
    # Execute the LINKED pause fragment across every head/tail wrap position.
    # A disabled threshold must not touch PA7; an enabled check may only clear
    # DDRA bit 7. The generic path enumeration above checks constant timing.
    for tail in range(256):
        for queued in range(256):
            for level in (0, 4):
                for initial in (0x55, 0xd5):
                    values={'uart_rx_head':(tail+queued)&255,
                            'uart_rx_tail':tail,'uart_rx_pause_level':level}
                    regs={'r18':0xa5,'r0':0x5a};ddra=initial;zero=carry=False
                    pc=symbols['uart_flow_begin']
                    while pc!=symbols['uart_fast_end']:
                        size,op,args=code[pc];nxt=pc+size
                        fields=args.split(';')[0].strip().split(', ')
                        if op=='lds':regs[fields[0]]=values[re.search(r'<([^>]+)>',args)[1]]
                        elif op=='sub':regs[fields[0]]=(regs[fields[0]]-regs[fields[1]])&255
                        elif op=='andi':regs[fields[0]]&=int(fields[1],0)
                        elif op=='and':regs[fields[0]]&=regs[fields[1]];zero=regs[fields[0]]==0
                        elif op=='cp':carry=regs[fields[0]]<regs[fields[1]]
                        elif op=='breq':nxt=target(args) if zero else nxt
                        elif op=='brcs':nxt=target(args) if carry else nxt
                        elif op=='cbi':
                            assert tuple(map(lambda x:int(x,0),fields))==(1,7)
                            ddra&=127
                        elif op=='rjmp':nxt=target(args)
                        elif op=='lpm':regs['r0']=0x5a
                        else:assert op=='nop',(op,args)
                        pc=nxt
                    assert ddra==(initial&127 if level and queued>=level else initial)
    print('PASS: linked PA7 pause behavior across 262144 wrapped queue/enable/pin states')
if '--inline' in sys.argv[2:]:
    for phase,expected in ((1,{(210,(62,))}),(2,{(210,(129,))}),(4,{(209,())})):
        result=inline_mixer(phase)
        if flow:expected={(cost+16,edges) for cost,edges in expected}
        assert result==expected,(phase,result,expected)
else:
    body, edges = mixer(2)
    assert body == 208, (body, 'must match AUDIO_OUT_HSYNC_CYCLES')
    # Edge timestamps: 1 LDI + 2 alignment + 4 CALL between pin writes.
    assert edges == [136 - 7], edges
    # Equalization path: 1 BRTC (not taken) + 1 LDI + 4 CALL.
    assert mixer(1)[1] == [68 - 6], mixer(1)
    assert mixer(4)[1] == []
    assert mixer(1)[0] == 143, mixer(1)
    # Phase 4 skips SBI, so its body is one cycle shorter than phase 2.
    assert mixer(4)[0] == 207, mixer(4)
calls = [(hex(a),op) for a,(size,op,args) in code.items()
         if op in ('call','rcall') and '<update_sound>' in args]
assert len(calls) == 5 and all(op == 'call' for _,op in calls), calls
entries = [(hex(a),op) for a,(size,op,args) in code.items()
           if op in ('call','rcall') and '<sub_video_mode80>' in args]
assert len(entries) == 1 and entries[0][1] == 'call', entries
print('PASS: UART paths='+str(uart_cycles)+'; mixer phases 1/2/4='+('226/226/225' if flow else '210/210/209' if '--inline' in sys.argv[2:] else '143/208/207')+' cycles; sync edges=68/136; five unrelaxed mixer calls')
