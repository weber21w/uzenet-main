#!/usr/bin/env python3
"""Bind write-first SPI byte/packet timing, negative control and prepared pixels.

This qualifies native emulation and resident instructions. Physical-board
timing, active row publication, complete streaming and gameplay remain open.
"""
from hashlib import sha256
import json
from pathlib import Path
import re
import subprocess
from summarize_repeat_video import binary,symbols
from rom import ROOT,write_if_changed


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def instruction_proof(native,budget,obj):
    """Check every relative branch, including the shared body across sections."""
    ns,bs=symbols(native),symbols(budget);nt,bt=binary(native,'.text'),binary(budget,'.text');result={}
    for name in ('spy_spi_pipeline_read','spy_spi_pipeline_packet'):
        section='.text.'+name;size=len(binary(obj,section));codes=[bytearray(text[s[name]:s[name]+size]) for text,s in ((nt,ns),(bt,bs))]
        count=0
        for line in subprocess.check_output(['avr-objdump','-r','-j',section,str(obj)],text=True).splitlines():
            if not re.match(r'^[0-9a-f]{8}\s+R_AVR_',line):continue
            offset,kind,value=line.split();offset=int(offset,16)
            target,addend=value.split('+');addend=int(addend,16);target=target.removeprefix('.text.')
            assert target in ('spy_spi_pipeline_read','spy_spi_pipeline_packet') and kind in ('R_AVR_7_PCREL','R_AVR_13_PCREL')
            for code,syms in zip(codes,(ns,bs)):
                opcode=int.from_bytes(code[offset:offset+2],'little')
                if kind=='R_AVR_13_PCREL':
                    assert opcode&0xf000==0xc000;relative=opcode&0xfff
                    if relative&0x800:relative-=4096
                    mask=0xf000
                else:
                    assert opcode&0xfc00 in (0xf000,0xf400);relative=(opcode>>3)&127
                    if relative&64:relative-=128
                    mask=0xfc07
                assert syms[name]+offset+2+relative*2==syms[target]+addend
                code[offset:offset+2]=(opcode&mask).to_bytes(2,'little')
            count+=1
        assert len(codes[0])==size and codes[0]==codes[1]
        result[name]=dict(bytes=size,verified_relative_relocations=count,normalized_instruction_sha256=sha256(codes[0]).hexdigest())
    return result


def main():
    root=ROOT/'data/tests';reports={}
    for name,filename in (('spi-pipeline-16','report.json'),('spi-pipeline-15','negative-control.json'),
                          ('pipeline-field-video','report.json'),('spi-pipeline-resident-budget','report.json')):
        path=root/name/filename;r=json.loads(path.read_text());assert r['passed']
        assert all(h(ROOT/p)==v for p,v in r['sources'].items()),('Stale source',name)
        assert all(h(p)==v for p,v in r.get('dependencies',{}).items()),('Stale dependency',name)
        elf=root/name/(name+'.elf');assert h(elf)==r['fixture_elf_sha256']
        raw=elf.with_suffix('.uze').read_bytes();code=binary(elf)
        assert raw[512:512+len(code)]==code and raw[0xf200:]==(ROOT/'data/SpyVsSpy.dat').read_bytes()
        assert raw[512+len(code):0xf200]==b'\xff'*(0xf200-512-len(code))
        if 'fixture_uze_sha256' in r:assert h(elf.with_suffix('.uze'))==r['fixture_uze_sha256']
        reports[name]=r
    positive,negative,video,budget=reports.values()
    assert positive['period']==16 and positive['timed_calls']==1648 and positive['native_rows']==5520 and len(positive['fields'])==23
    assert not positive['negative_control'] and positive['out_before_in_verified'] and positive['external_memory_unchanged']
    assert positive['maximum_block_bytes']==128 and positive['maximum_packet_bytes']==100
    bulk=[r for r in positive['results'] if r['kind']<2];packets=[r for r in positive['results'] if r['kind']>=2]
    assert len(bulk)==1172 and len(packets)==476
    assert {r['count'] for r in bulk if r['kind']==0}==set(range(256))
    for row in positive['results']:
        assert not row['collision'] and not row['data_mismatch']
        if row['accepted']:
            n=row['packet_bytes'];assert row['clocks']==16*n+(28 if row['kind']>=2 else 12)
    assert negative['period']==15 and negative['negative_control'] and negative['timed_calls']==4 and negative['negative_collisions']==3
    assert [r['data_mismatch'] for r in negative['results']]==[False,True,True,True]
    assert video['native_preparation_calls']==46 and video['prepared_native_fields']==23 and video['beam_pixels']==67584
    assert sum(r['unsupported_emphasis'] for r in video['results'])==2 and video['native_view_packet_palette_preparation']
    for row in video['results']:assert h(root/'pipeline-field-video'/row['name']/'fixture.uze')==video['fixture_uze_sha256']
    assert h(root/'spi-pipeline-16/run/fixture.uze')==positive['fixture_uze_sha256']
    assert h(root/'spi-pipeline-15/run/fixture.uze')==negative['fixture_uze_sha256']
    assert budget['write_first_transport_included'] and budget['transport_period']==16
    assert budget['fixture_program_bytes']==61407 and budget['remaining_before_missing_code']==33
    intervals=sorted(budget['sram_sections'].values());assert all(0x100<=s<e<=0x1100 for s,e in intervals)
    assert all(a[1]<=b[0] for a,b in zip(intervals,intervals[1:]))
    counted=sum(e-s for s,e in intervals)+sum(budget['excluded_caller_buffers'].values());assert counted==3895
    elf=root/'spi-pipeline-resident-budget/spi-pipeline-resident-budget.elf'
    sizes={p[0]:int(p[1]) for line in subprocess.check_output(['avr-size','-A',str(elf)],text=True).splitlines() if len(p:=line.split())==3 and p[0].startswith('.')}
    assert sizes['.text']+sizes.get('.data',0)==61407
    protection=budget['relaxation']
    for row in protection['objects']:
        assert h(row['source'])==row['source_sha256'] and h(row['object'])==row['object_sha256']
        assert int.from_bytes(Path(row['object']).read_bytes()[36:40],'little')==row['elf_flags']
        assert bool(row['elf_flags']&0x80)!=row['relaxation_disabled']
    pipeline=next(r for r in protection['objects'] if Path(r['source']).name=='spi_pipeline.S');assert pipeline['relaxation_disabled']
    proof=instruction_proof(root/'spi-pipeline-16/spi-pipeline-16.elf',elf,pipeline['object'])
    assert sum(r['bytes'] for r in proof.values())==100
    original=Path(protection['crt_source']).read_bytes();crt=Path(protection['crt_fixed']).read_bytes()
    assert h(protection['crt_source'])==protection['crt_original_sha256'] and h(protection['crt_fixed'])==protection['crt_fixed_sha256']
    assert original[:36]==crt[:36] and original[40:]==crt[40:] and int.from_bytes(crt[36:40],'little')==int.from_bytes(original[36:40],'little')&~0x80
    parent_path=root/'repeat-rx-summary.json';parent=json.loads(parent_path.read_text());assert parent['passed']
    assert parent['qualification_makefile_sha256']==h(ROOT/'default/Makefile.packed')
    earlier=json.loads((root/'packed-summary.json').read_text());assert earlier['passed']
    for field in positive['fields']:
        raw=(ROOT/field['source']).read_bytes();assert field['rows']==240 and sha256(raw[606:]).hexdigest()==field['packet_stream_sha256']
        assert earlier['native_repeat_field_archives'][field['source']]==h(ROOT/field['source'])
    for row in video['results']:assert earlier['native_repeat_field_archives'][row['source']]==h(ROOT/row['source'])
    current_path=root/'stream-runtime/current-binding.json';current=json.loads(current_path.read_text());assert current['passed']
    assert parent['current_build_binding_sha256']==h(current_path)
    assert h(ROOT/'default/SpyVsSpy.uze')==current['uze_sha256'] and h(ROOT/'default/SpyVsSpy.elf')==current['current_elf_sha256']
    result=dict(passed=True,scope=__doc__,reports={n:h(root/n/('negative-control.json' if n=='spi-pipeline-15' else 'report.json')) for n in reports},
                block_timed_calls=1172,packet_timed_calls=476,native_stream_rows=5520,prepared_native_calls=46,prepared_beam_pixels=67584,
                write_first_period=16,maximum_block_bytes=128,maximum_packet_bytes=100,max_packet_cycles=1628,prior_max_packet_cycles=1829,
                negative_period=15,negative_collisions=3,tested_resident_transport=proof,partial_program_bytes=61407,counted_sram_bytes=3895,
                remaining_before_missing_code=33,remaining_before_final_services_and_stack=201,parent_rx_summary_sha256=h(parent_path),
                current_build_binding_sha256=h(current_path),normal_uze_sha256=current['uze_sha256'],
                qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),tool_sha256=h(Path(__file__)),
                datasheet=positive['datasheet'],physical_board_qualified=False,raster_overlap_qualified=False,
                repeat_shadow_receiver_still_uses_18_clock_spacing=True,full_field_streaming_implemented=False,gameplay_integrated=False,uzenet_implemented=False)
    write_if_changed(root/'spi-pipeline-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: 16-clock write-first data, 15-clock failure control, prepared native pixels and resident transport')


if __name__=='__main__':main()
