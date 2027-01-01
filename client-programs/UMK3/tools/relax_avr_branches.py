"""Shorten compiler long-branch pairs after exact-sequence outlining.

Only foreground C is eligible. Marking must leave the linked BIN unchanged.
The final linker still enforces every signed seven-bit branch displacement.
"""
from pathlib import Path
import hashlib,re
from fixed_asm import Elf

INVERSE={'breq':'brne','brne':'breq','brlo':'brsh','brsh':'brlo','brlt':'brge','brge':'brlt','brmi':'brpl','brpl':'brmi'}
SKIPS={'cpse','sbrc','sbrs','sbic','sbis'}
EXCLUDE={'main','CaptureInput','InputStamped','InputStart','AudioBusWait','ClockField'}

def mark(source,actor):
    allow=set()
    for p in Path(actor).iterdir():
        if p.suffix in ('.c','.inc','.h'):
            text=re.sub(r'/\*.*?\*/|//[^\n]*','',p.read_text(),flags=re.S)
            allow.update(re.findall(r'\b([A-Z]\w+)\s*\([^;{}()]*\)\s*\{',text))
    lines=source.splitlines(keepends=True);fn=None;app=False;previous=[];candidates=[]
    for i,line in enumerate(lines):
        text=line.strip();m=re.match(r'\.type\s+([^,]+),\s*@function',text)
        if m:fn=m[1];previous=[];continue
        if text.startswith('.size '):fn=None;previous=[];continue
        if re.fullmatch(r'(?:/\*\s*)?#APP(?:\s*\*/)?',text):app=True;previous=[];continue
        if re.fullmatch(r'(?:/\*\s*)?#NO_?APP(?:\s*\*/)?',text):app=False;previous=[];continue
        ins=re.fullmatch(r'([a-z][a-z0-9]*)\s*(.*?)(?:\s*;.*)?',text)
        if not ins:continue
        op,arg=ins.groups();eligible=fn and fn.split('.')[0] in allow-EXCLUDE and not app
        safe=not any(p in SKIPS or re.fullmatch(r'\.[+-]\d+',a) for p,a in previous[-2:])
        if eligible and safe and op in INVERSE and arg=='.+2' and i+1<len(lines):
            jump=re.fullmatch(r'\s*rjmp\s+(\.L[\w.$]+)\s*',lines[i+1])
            if jump:
                n=len(candidates);candidates.append(dict(number=n,function=fn,start='__umk3_branch_'+str(n),end='__umk3_branch_'+str(n)+'_end',target='__umk3_branch_'+str(n)+'_target',target_label=jump[1],condition=op,inverse=INVERSE[op],source_line=i+1,original_pair=lines[i]+lines[i+1]))
        previous.append((op,arg));previous=previous[-2:]
    before={};after={};targets={}
    for row in candidates:
        i=row['source_line']-1;before[i]=row['start'];after[i+2]=row['end'];targets.setdefault(row['target_label'],[]).append(row['target'])
    def labels(names):return ''.join('.global '+n+'\n'+n+':\n' for n in names)
    marked=[];found=set()
    for i,line in enumerate(lines):
        if i in after:marked.append(labels([after[i]]))
        if i in before:marked.append(labels([before[i]]))
        key=line.strip().removesuffix(':') if line.strip().endswith(':') else ''
        if key in targets:marked.append(labels(targets[key]));found.add(key)
        marked.append(line)
    if len(lines) in after:marked.append(labels([after[len(lines)]]))
    assert found==set(targets),'A branch target is not a local source label'
    return ''.join(marked),candidates

def select(candidates,elf_path,margin=8,forced_numbers=None):
    elf=Elf(elf_path);chosen=[]
    for row in candidates:
        start=elf.symbols[row['start']]['value'];end=elf.symbols[row['end']]['value'];target=elf.symbols[row['target']]['value']
        raw=elf.at(start,end-start)
        if len(raw)!=4:continue
        branch=int.from_bytes(raw[:2],'little');jump=int.from_bytes(raw[2:],'little')
        # BRxx +1 word must skip precisely the two-byte RJMP.
        if branch&0xfc00 not in (0xf000,0xf400) or (branch>>3)&127!=1 or jump&0xf000!=0xc000:continue
        offset=jump&4095;offset=offset-4096 if offset&2048 else offset
        assert start+4+offset*2==target,'Marked RJMP and its local target differ'
        delta=target-(start+2)
        # A caller can reserve margin for CALL-relaxation changes, or use
        # checked native link retries at the architectural range limits.
        if target!=end and ((forced_numbers is not None and row['number'] in forced_numbers) or (forced_numbers is None and -128+margin<=delta<=126-margin)):
            chosen.append(dict(row,reference_pc=start,reference_end=end,reference_target=target,original_bytes=raw.hex()))
    if forced_numbers is not None:assert {r['number'] for r in chosen}==set(forced_numbers),'Pinned branch selection no longer matches the compiler pairs'
    return chosen

def rejected_sites(error,object_path,chosen):
    elf=Elf(object_path);found=set();entries=re.findall(r'\((\.text\.[^+]+)\+0x([0-9a-f]+)\): relocation truncated to fit: R_AVR_7_PCREL',error)
    assert entries,'Unexpected linker failure, not a short branch range'
    for section,offset in entries:
        matches=[r['number'] for r in chosen if elf.sections[elf.symbols[r['start']]['section']]['name']==section and elf.symbols[r['start']]['value']==int(offset,16)]
        assert len(matches)==1,('Range failure did not identify exactly one transformed branch',section,offset,matches)
        found.update(matches)
    return found

def shorten(marked,chosen):
    lines=marked.splitlines(keepends=True);starts={r['start']:r for r in chosen};out=[];i=0;found=set()
    while i<len(lines):
        out.append(lines[i]);label=lines[i].strip().removesuffix(':')
        if lines[i].strip().endswith(':') and label in starts:
            row=starts[label];assert ''.join(lines[i+1:i+3])==row['original_pair']
            out.append('\t'+row['inverse']+' '+row['target_label']+'\n');i+=2;found.add(label)
        i+=1
    assert found==set(starts)
    return ''.join(out)

def metadata(original,marked,shortened,candidates,chosen):
    return dict(experimental=True,production_ready=False,candidate_count=len(candidates),shortened_count=len(chosen),sites=chosen,original_assembly_sha256=hashlib.sha256(original.encode()).hexdigest(),marked_assembly_sha256=hashlib.sha256(marked.encode()).hexdigest(),shortened_assembly_sha256=hashlib.sha256(shortened.encode()).hexdigest(),scope='Complement BRxx plus RJMP becomes one direct BRxx, only at linked short-range local targets; adjacent skip/numeric control entries excluded, foreground C only. Reference marking must preserve all original program bytes; fixed assembly is untouched. Linked control-flow and full-game validation remain required.')
