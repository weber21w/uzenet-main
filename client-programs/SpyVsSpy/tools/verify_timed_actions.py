#!/usr/bin/env python3
"""Independently check compact AVR sites, constants and native control flow."""
import argparse
from hashlib import sha256
import json
import re
import sys
from pathlib import Path
from disassemble import decode
from rom import ROOT,Rom,source_rom,write_if_changed


def verify():
    directory=ROOT/'data/native/timed-actions';source=directory/'actions.S';text=source.read_text()
    meta=json.loads((directory/'manifest.json').read_text());rom=Rom.read(source_rom())
    assert meta['rom_sha256']==rom.digest and meta['output_sha256']==sha256(source.read_bytes()).hexdigest()
    assert not re.search(r'^\s*(?:ijmp|icall|eijmp|eicall)\b',text,re.M)
    markers=list(re.finditer(r'^\.Lca_([0-9a-f]{4}): /\* \$[0-9A-F]{4}: .*? \*/$',text,re.M))
    assert len(markers)==len(meta['source_instructions'])==1949
    blocks={int(match[1],16):text[match.end():markers[i+1].start() if i+1<len(markers) else text.index('\n.Lca_pc:')]
        for i,match in enumerate(markers)}
    assert set(blocks)=={row['pc'] for row in meta['source_instructions']}
    calls={};branches=0;operands=0
    for row in meta['source_instructions']:
        pc=row['pc'];name,mode,raw,operand,target=decode(rom.prg,pc);block=blocks[pc]
        assert (row['bytes'],row['mnemonic'],row['mode'])==(raw.hex(),name,mode)
        words=re.findall(r'^\s*\.word\s+(\d+)(?:,(\d+))?$',block,re.M)
        assert len(words)==1 and int(words[0][0])==pc,(hex(pc),'inline source address')
        if mode not in ('i','a','r','j') and name not in ('JSR','JMP'):
            assert words[0][1] and int(words[0][1])==operand,(hex(pc),'constant operand')
            helper=f'{name.lower()}_{mode}_{row["base_cycles"]}'
            assert f'call .Lca_op_{helper}\n' in block,(hex(pc),'native operation')
            calls[pc]=helper;operands+=1
        else:assert not words[0][1],hex(pc)
        if mode=='r':
            cross=int(bool(((pc+2)^target)&0xff00));helper=f'{name.lower()}_{cross}'
            assert f'call .Lca_op_{helper}\n' in block and f'jmp .Lca_{target:04x}\n' in block
            assert 'tst r13\n' in block and f'breq .Lca_fall_{pc:04x}\n' in block
            calls[pc]=helper;branches+=1
        elif name in ('JSR','JMP') and mode!='j':
            assert ('call' if name=='JSR' else 'jmp')+f' .Lca_{target:04x}\n' in block
            assert target in blocks,(hex(pc),'unresolved native target')
        elif name=='RTS':assert re.search(r'^\s*ret$',block,re.M)
        if name in ('JSR','JMP','RTS') and mode!='j' or mode in ('i','a'):
            assert f'call .Lca_work_{row["base_cycles"]}\n' in block
    assert set(calls.values())==set(meta['static_native_helpers']) and len(set(calls.values()))==57
    # Inline constants are skipped using the *native* caller return address.
    for words,label in ((1,'pc'),(2,'parameters')):
        block=text.split(f'.Lca_{label}:\n',1)[1].split('    ret\n',1)[0]
        instructions=[line.strip() for line in block.splitlines() if line.strip()]
        expected=['pop r19','pop r18','pop r27','pop r26','movw r30,r26','lsl r30','rol r31','lpm r16,Z+','lpm r17,Z+']
        if words==2:expected+=['lpm r22,Z+','lpm r23,Z+']
        expected += [f'adiw r26,{words}','push r26','push r27','push r18','push r19']
        assert instructions==expected,label
    indirect=text.split('.Lca_indirect:\n',1)[1].split('\n.Lca_op_',1)[0]
    assert indirect.index('ZGET r8,0x5e')<indirect.index('rjmp .Lca_done')
    assert indirect.index('ZGET r10,0x5f')<indirect.index('rjmp .Lca_done')
    for key,values in meta['resolved_dispatch_tables'].items():
        pc=int(key);block=text.split(f'.Lca_dispatch_{pc:04x}:\n',1)[1].split('\n.Lca_dispatch_',1)[0]
        actual={int(value,16) for value in re.findall(r'^\s*jmp \.Lca_([0-9a-f]{4})$',block,re.M)}
        assert actual==set(values) and actual<=set(blocks)
        assert 'ZGET' not in block # Dispatch uses the pre-callback latched pointer.
    for key,row in meta['nonlocal_returns'].items():
        caller=int(key);escape=row['first_pla'];assert rom.prg[escape-0x8000:escape-0x8000+3]==b'\x68\x68\x60'
        assert f'ldi r18,lo8({caller+2})\n    mov r9,r18' in blocks[caller]
        assert 'pop r18\n    pop r18\n    mov r2,r9' in blocks[escape]
        assert f'ldi r18,hi8({caller+2})\n    mov r2,r18' in blocks[escape+1]
    report=dict(passed=True,tool_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),rom_sha256=rom.digest,
        assembly_sha256=sha256(source.read_bytes()).hexdigest(),manifest_sha256=sha256((directory/'manifest.json').read_bytes()).hexdigest(),
        source_sites=len(blocks),native_helper_forms=len(set(calls.values())),constant_operand_sites=operands,
        native_branch_sites=branches,source_opcode_fetch=False,source_pc_dispatch=False,
        indirect_pointer_latched_before_work=True,nonlocal_return_specializations=len(meta['nonlocal_returns']),
        helper_by_source_pc={str(pc):helper for pc,helper in calls.items()})
    write_if_changed(directory/'verification.json',json.dumps(report,indent=2)+'\n')
    print('PASS: compact native format;',len(blocks),'source sites,',len(set(calls.values())),'statically selected helper forms',flush=True)
    return report


if __name__=='__main__':verify()
