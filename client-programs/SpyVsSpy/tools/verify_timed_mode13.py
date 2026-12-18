#!/usr/bin/env python3
"""Independently check dense native sites, constant operands and call islands."""
from hashlib import sha256
import json
import re
import sys
from disassemble import decode
from generate_timed_mode13 import ENTRIES,TABLES,SLOTS,targets,graph
from rom import ROOT,Rom,source_rom,write_if_changed


def verify():
    directory=ROOT/'data/native/timed-mode13';source=directory/'world.S';text=source.read_text()
    meta=json.loads((directory/'manifest.json').read_text());rom=Rom.read(source_rom());nodes=graph(rom)
    assert meta['rom_sha256']==rom.digest and meta['output_sha256']==sha256(source.read_bytes()).hexdigest()
    assert not meta['source_opcode_fetch'] and not meta['source_pc_dispatch'] and not meta['diagnostic_pc_words']
    assert meta['entries']=={str(pc):f'spy_timed_{name}_{pc:04x}' for pc,name in ENTRIES.items()}
    assert meta['resolved_dispatch_tables']=={str(pc):targets(rom,pc) for pc in TABLES}
    # The sole ICALL is the public wrapper's statically relocated AVR entry.
    assert re.findall(r'^\s*(?:ijmp|icall|eijmp|eicall)\b',text,re.M)==['    icall']
    markers=list(re.finditer(r'^\.Lcw_([0-9a-f]{4}): /\* \$[0-9A-F]{4}: .*? \*/$',text,re.M))
    assert len(markers)==len(nodes)==len(meta['source_instructions'])
    islands=dict(re.findall(r'^(\.Lcw_near_\d+_\w+):\n    jmp (\.Lcw_\w+)$',text,re.M))
    constant_islands={}
    for label,low,high,helper in re.findall(r'^(\.Lcw_near_\d+_\w+):\n    ldi r22,lo8\(([^\n]+)\)\n(?:    ldi r23,hi8\(([^\n]+)\)\n)?    jmp (\.Lcw_\w+)$',text,re.M):
        islands[label]=helper;constant_islands[label]=(low,high)
    assert islands
    end=text.index('\n.Lcw_parameter:')
    blocks={int(m[1],16):text[m.end():markers[i+1].start() if i+1<len(markers) else end] for i,m in enumerate(markers)}
    calls={};branches=0;constants=0
    escapes={p:(c,n) for c,(_,e) in SLOTS.items() for n,p in enumerate((e,e+1))}
    for row in meta['source_instructions']:
        pc=row['pc'];name,mode,raw,operand,target=decode(rom.prg,pc)
        assert (name,mode,raw.hex())==(row['mnemonic'],row['mode'],row['bytes'])
        assert row['rom_file_offset']==pc-0x8000+16 and row['prg_offset']==pc-0x8000
        source_mode=mode
        if mode=='w' and operand<0x2000:
            address=operand&0x7ff
            if address<256:mode,operand='z',address
            elif 0x400<=address<0x440:mode,operand='h',f'SPY_STATE_PAGE4+{address-0x400}'
            elif 0x7a0<=address<0x7b0:mode,operand='h',f'SPY_STATE_PAGE7+{address-0x7a0}'
        elif mode=='w' and operand>=0x8000 and name in ('LDA','LDX','LDY','AND','ORA','EOR','BIT','ADC','SBC','CMP','CPX','CPY'):
            mode,operand='n',rom.prg[operand-0x8000]
        assert (mode,operand)==(row['lowered_mode'],row['lowered_operand']),(hex(pc),'lowering')
        block=blocks[pc].split('\n    rjmp .Lcw_block_')[0]
        references=re.findall(r'^    (rcall|rjmp) (\.Lcw_near_\d+_\w+)$',block,re.M)
        assert len(references)==1,(hex(pc),references)
        op,near=references[0];helper=islands[near]
        words=re.findall(r'^    \.word (.*)$',block,re.M)
        if name in ('JSR','JMP') and mode!='j':
            assert op=='rcall' and helper=='.Lcw_'+('call' if name=='JSR' else 'jump')
            assert words==[f'pm(.Lcw_{target:04x})'] and target in blocks
        elif name=='JMP':
            assert helper=='.Lcw_indirect' and words==[] and f'jmp .Lcw_dispatch_{pc:04x}' in block
        elif mode=='r':
            cross=int(bool(((pc+2)^target)&0xff00));key=f'{name.lower()}_{cross}'
            assert helper=='.Lcw_op_'+key and words==[f'pm(.Lcw_{target:04x})'];calls[pc]=key;branches+=1
        elif name in ('RTS','RTI'):assert helper=='.Lcw_rts' and op=='rjmp' and not words
        elif name in ('PHA','PLA'):
            assert helper==f'.Lcw_work_{row["base_cycles"]}' and not words
            if name=='PHA':assert 'push r2' in block
            elif pc not in escapes:assert 'pop r2\n    mov r6,r2' in block
            else:
                caller,high=escapes[pc]
                expected=(f'ldi r18,hi8({caller+2})\n    mov r2,r18' if high else 'pop r18\n    pop r18\n    mov r2,r9')
                assert expected+'\n    mov r6,r2' in block
        else:
            key=f'{name.lower()}_{mode}_{row["base_cycles"]}'
            assert helper=='.Lcw_op_'+key and op=='rcall';calls[pc]=key
            assert not words
            if mode not in ('i','a'):
                if near in constant_islands:
                    low,high=constant_islands[near]
                    assert low==str(operand) and high==(str(operand) if mode in ('w','wx','wy') else ''),(hex(pc),'constant island operands')
                else:
                    assert f'ldi r22,lo8({operand})' in block,(hex(pc),'constant low operand')
                    if mode in ('w','wx','wy'):assert f'ldi r23,hi8({operand})' in block,(hex(pc),'constant high operand')
                constants+=1
        if pc in SLOTS:assert f'ldi r18,lo8({pc+2})\n    mov r9,r18' in block
    assert '.Lcw_address_h:\n    ldi r23,hi8(SPY_STATE_PAGE4)\n    ret' in text
    assert '.Lcw_done:\n    mov r20,r12\n    jmp spy_timed_service_instruction' in text
    for pc,name,raw in ((0x8ff2,'request',bytes.fromhex('a5 07 29 08 d0 fa')),(0x910a,'counter',bytes.fromhex('a5 81 d0 fc'))):
        assert rom.prg[pc-0x8000:pc-0x8000+len(raw)]==raw
        assert f'call spy_m13_wait_{name}\n    tst r24\n    breq .Lcw_wait_scalar_{pc:04x}\n    rjmp .Lcw_{pc:04x}' in blocks[pc]
    for key in meta['static_native_helpers']:
        if key.startswith(('inc_','dec_','asl_','lsr_','rol_','ror_')) and key.split('_')[1] in ('wx','wy','iy'):
            mode=key.split('_')[1]
            assert f'.Lcw_op_{key}:\n' in text
            body=text.split(f'.Lcw_op_{key}:\n',1)[1].split('\n.Lcw_',1)[0]
            assert f'call .Lcw_read_fixed_{mode}' in body
    assert meta['guarded_oam_batches'] and meta['constant_register_operands']
    for pc,name in ((0x909c,'copy'),(0x908e,'clear')):
        b=blocks[pc]
        assert f'call spy_fast_oam_{name}\n    tst r24\n    breq .Lcw_scalar_{pc:04x}\n    rjmp .Lcw_{pc:04x}' in b
    assert nodes[0x90a5][4]==0x909c and nodes[0x9097][4]==0x908c
    assert nodes[0x908c][0:2]==('LDA','n') and nodes[0x908c][3]==240
    assert set(calls.values())==set(meta['static_native_helpers'])
    assert '.Lcw_indirect:\n    ZGET r8,0x5e\n    ZGET r10,0x5f' in text
    for pc in TABLES:
        start=text.index(f'\n.Lcw_dispatch_{pc:04x}:');stop=text.find('\n.Lcw_dispatch_',start+1)
        block=text[start:stop if stop!=-1 else len(text)]
        assert set(int(t,16) for t in re.findall(r'^    jmp \.Lcw_([0-9a-f]{4})$',block,re.M))==set(targets(rom,pc))
    # The helper advances native site returns by one constant word, rather
    # than reading an original source opcode/address to choose an operation.
    assert 'lpm r22,Z+\n    lpm r23,Z\n    adiw r26,1' in text
    result=dict(passed=True,tool_sha256=sha256(__file__.encode()).hexdigest(),source_sites=len(nodes),
        source_bytes=sum(len(n[2]) for n in nodes.values()),native_helper_forms=len(meta['static_native_helpers']),
        source_branch_sites=branches,constant_operand_sites=constants,local_call_trampolines=len(islands),
        native_control_relocations=True,guarded_oam_loops=[0x909c,0x908e],constant_operands_in_registers=True,indirect_pointer_latched_before_work=True,source_opcode_fetch=False,source_pc_dispatch=False,
        assembly_sha256=sha256(source.read_bytes()).hexdigest(),manifest_sha256=sha256((directory/'manifest.json').read_bytes()).hexdigest())
    result['tool_sha256']=sha256((ROOT/'tools/verify_timed_mode13.py').read_bytes()).hexdigest()
    write_if_changed(directory/'verification.json',json.dumps(result,indent=2)+'\n')
    print('PASS: dense native format',len(nodes),'sites,',len(islands),'local call trampolines')


if __name__=='__main__':verify()
