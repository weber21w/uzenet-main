"""Share repeated straight-line native instructions, outside all video/IRQ code.

CALL/RET preserve registers and SREG. Helpers contain no control flow, stack
access, I/O or calls; their only extra work is the eight-cycle call/return.
Absolute calls avoid distance assumptions. The original bytecode's native
entry labels and every branch boundary remain in place.
"""
import collections
import re

SAFE = re.compile(r'^(ldi|mov|movw|lds|sts|ld|ldd|st|std|add|adc|sub|subi|sbc|sbci|adiw|sbiw|and|andi|or|ori|eor|clr|swap|lsl|lsr|rol|ror|com|neg|inc|dec|mul|cp|cpc|cpi|bst|bld|lpm)\s')

def compact(lines):
    # Two adjacent aligned byte copies are exactly one MOVW (flags unchanged).
    result = []
    at = 0
    while at < len(lines):
        a = re.fullmatch(r'mov r(\d+),r(\d+)', lines[at].strip())
        b = re.fullmatch(r'mov r(\d+),r(\d+)', lines[at+1].strip()) if at+1 < len(lines) else None
        if a and b:
            d,s = map(int,a.groups()); dd,ss = map(int,b.groups())
            if not d%2 and not s%2 and dd==d+1 and ss==s+1:
                result.append(f'movw r{d},r{s}');at+=2;continue
        result.append(lines[at]);at+=1
    lines=result;helpers=[];saved=0
    def safe(s):
        return bool(SAFE.match(s)) and not re.search(r'\.L|[0-9]+[fb]\b|__SP|[gs]\(',s)
    for serial in range(128):
        best=None
        for length in range(2,13):
            groups=collections.defaultdict(list)
            for i in range(len(lines)-length+1):
                seq=tuple(s.strip() for s in lines[i:i+length])
                if all(safe(s) for s in seq):
                    sites=groups[seq]
                    if not sites or i>=sites[-1]+length:sites.append(i)
            for seq,sites in groups.items():
                size=sum(4 if s.split()[0] in ('lds','sts') else 2 for s in seq)
                gain=len(sites)*(size-4)-size-2
                if gain>0 and (best is None or gain>best[0]):best=(gain,seq,sites)
        if best is None:break
        gain,seq,sites=best;saved+=gain
        name=f'wolf_shared_{serial}'
        for i in reversed(sites):lines[i:i+len(seq)]=['call '+name]
        helpers.extend([name+':',*seq,'ret'])
    if helpers:
        # A jump preserves fallthrough too; the pool stays near the middle so
        # the measured linker can use short calls for nearby sites.
        middle=len(lines)//2
        candidates=[i+1 for i,s in enumerate(lines[:-1]) if s.strip()=='ret'
                    and i and not lines[i-1].strip().startswith(('br','sbr','cpse','sbic','sbis'))]
        insert=min(candidates,key=lambda i:abs(i-middle))
        lines[insert:insert]=['rjmp wolf_shared_end',*helpers,'wolf_shared_end:']
    print('Native shared helpers:',len(helpers),'lines;',saved,'flash bytes saved')
    return lines
