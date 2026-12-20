#!/usr/bin/env python3
"""Check fixed-hot-state edits, addresses, liveness certificates and relocations.

This validates the selected transformation against its native inputs. The
single loaded source ZP is an explicit build ABI condition. Original-ROM
execution oracles separately validate game behavior; IRQs/timing remain open.
"""
from hashlib import sha256
import json
from pathlib import Path
import struct
from native_hot_state import Analysis,FLAGS,XL,XH
from native_outline import Object


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def verify(path):
    path=Path(path).resolve();manifest=json.loads(path.read_text())
    assert manifest['tool_sha256']==h(Path(__file__).with_name('native_hot_state.py'))
    assert manifest['rewrite_tool_sha256']==h(Path(__file__).with_name('native_edits.py'))
    before=[];after=[]
    for record in manifest['objects']:
        assert h(record['source'])==record['source_sha256'] and h(record['output'])==record['output_sha256']
        before.append(Object(record['source']));after.append(Object(record['output']))
    analysis=Analysis([o.path for o in before],manifest['code_paths'])
    selected=set(manifest['selected']);fixed=set(manifest['fixed_source'])
    calculated=analysis.sites(selected&fixed)+analysis.pointer_sites(selected,fixed)
    assert calculated==manifest['sites'],'Liveness/site certificate changed'
    spans={}
    for site in calculated:spans.setdefault((site['object'],site['section']),[]).append(site)
    for sites in spans.values():sites.sort(key=lambda s:s['begin'])
    def mapped(number,index,value):
        delta=0
        for site in spans.get((number,index),()):
            if value<=site['begin']:break
            assert value>=site['end'],('Interior runtime target',number,index,value)
            delta+=2
        return value-delta
    definitions={s.name:(n,s) for n,o in enumerate(before) for s in o.symbols
                 if s.info>>4 and 0<s.section<len(o.sections)}
    def canonical(number,r,old=False):
        obj=before[number] if old else after[number];symbol=obj.symbols[r.symbol];addend=r.addend
        if symbol.info>>4:
            if old and 0<symbol.section<len(obj.sections) and obj.sections[symbol.section].flags&2:
                addend=mapped(number,symbol.section,symbol.value+addend)-mapped(number,symbol.section,symbol.value)
            elif old and symbol.section==0 and symbol.name in definitions:
                owner,definition=definitions[symbol.name]
                addend=mapped(owner,definition.section,definition.value+addend)-mapped(owner,definition.section,definition.value)
            return r.kind,'global',symbol.name,addend
        value=symbol.value+addend
        if old and 0<symbol.section<len(obj.sections) and obj.sections[symbol.section].flags&2:
            value=mapped(number,symbol.section,value)
        return r.kind,number,symbol.section,value
    count=bytes_checked=relocs_checked=0
    for number,old in enumerate(before):
        new=after[number]
        for index,section in enumerate(old.sections):
            if not section.flags&2:continue
            if section.kind==8:
                assert new.sections[index].size==section.size;continue
            sites=spans.get((number,index),());start=position=0;expanded=bytearray();inserted=set()
            for site in sites:
                begin,end=site['begin'],site['end'];size=begin-start
                expanded.extend(new.sections[index].data[position:position+size]);position+=size
                raw=new.sections[index].data[position:position+4]
                relocs=[r for r in new.relocations[index] if position<=r.offset<position+4]
                zp=manifest['required_loaded_source_zp_symbol']
                if site['kind']=='constant_zp_pointer':
                    assert raw==struct.pack('<HH',0xe0a0,0xe0b0)
                    assert not site['live_out']&FLAGS
                    expected=[(position,6,zp,site['zp_offset']),(position+2,7,zp,site['zp_offset'])]
                else:
                    assert int.from_bytes(raw[:2],'little')==((0x9200 if site['store'] else 0x9000)|(site['register']<<4))
                    assert not site['live_out']&(XL|XH)
                    if site['kind']=='direct_zp':
                        assert not site['live_out']&FLAGS
                        expected=[(position+2,4,zp,site['zp_offset'])]
                    elif 'symbol' in site['expression']:
                        expression=site['expression'];symbol=old.symbols[expression['symbol']]
                        expected=[(position+2,4,symbol.name,expression['addend'])]
                    else:
                        assert int.from_bytes(raw[2:],'little')==site['expression']['address'];expected=[]
                actual=[(r.offset,r.kind,new.symbols[r.symbol].name,r.addend) for r in relocs]
                assert actual==expected,(number,index,begin,'Address relocation',actual,expected)
                inserted.update(r.offset for r in relocs)
                expanded.extend(section.data[begin:end]);start=end;position+=4;count+=1
            expanded.extend(new.sections[index].data[position:])
            assert bytes(expanded)==section.data,(number,index,'Retained bytes')
            expected=[(mapped(number,index,r.offset),canonical(number,r,True)) for r in old.relocations[index]
                      if not any(s['begin']<=r.offset<s['end'] for s in sites)]
            actual=[(r.offset,canonical(number,r)) for r in new.relocations[index] if r.offset not in inserted]
            assert sorted(expected)==sorted(actual),(number,index,'Retained relocations')
            bytes_checked+=len(expanded);relocs_checked+=len(expected)
        for index,symbol in enumerate(old.symbols):
            if 0<symbol.section<len(old.sections) and old.sections[symbol.section].flags&2:
                assert new.symbols[index].value==mapped(number,symbol.section,symbol.value)
                if symbol.size:
                    assert new.symbols[index].size==mapped(number,symbol.section,symbol.value+symbol.size)-mapped(number,symbol.section,symbol.value)
    report=dict(passed=True,scope=__doc__,tool_sha256=h(Path(__file__)),manifest_sha256=h(path),
        sites=count,allocated_bytes_checked=bytes_checked,retained_relocations_checked=relocs_checked,
        source_zp_abi='All selected source calls use the configured loaded spy_oam ZP.',
        liveness_recomputed=True,opaque_test_and_production_services=True,
        production_irq_qualified=False,production_timing_qualified=False)
    path.with_name('verification.json').write_text(json.dumps(report,indent=2)+'\n')
    print(f'PASS: {count} RAM access edits, liveness certificates and {relocs_checked} retained relocations')
    return report


if __name__=='__main__':
    import argparse
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('manifest');verify(p.parse_args().manifest)
