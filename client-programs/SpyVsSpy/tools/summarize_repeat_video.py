#!/usr/bin/env python3
"""Bind direct repeat pixels/cadence and the partial resident allocation.

Rows are installed by the debugger before HSYNC. Active SPI reception, source
work/audio control, physical NES geometry, gameplay and networking remain open.
"""
from hashlib import sha256
import json
from pathlib import Path
import re
import subprocess
import tempfile
from rom import ROOT,write_if_changed


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def symbols(elf):
    return {p[2]:int(p[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}


def binary(path,section=None):
    with tempfile.TemporaryDirectory(prefix='spy-repeat-proof-') as temp:
        target=Path(temp)/'code.bin'
        subprocess.run(['avr-objcopy','-O','binary',*(['-j',section] if section else []),str(path),str(target)],check=True)
        return target.read_bytes()


def relocated_helpers(native_elf,budget_elf,native_object,budget_object):
    """Compare all instructions; only verify-and-normalize SRAM address words.

    The fixed helpers use no external calls. Their relative branches/RCALLs
    must match exactly; .bss absolute references must follow the actual rows
    symbol in each link. No arbitrary byte differences are accepted.
    """
    ns,bs=symbols(native_elf),symbols(budget_elf)
    nc,bc=binary(native_elf,'.text'),binary(budget_elf,'.text');result={}
    for name in ('spy_packed_hsync','spy_packed_prefix','spy_packed_draw_line'):
        section='.text.'+name
        nobj,bobj=binary(native_object,section),binary(budget_object,section)
        assert nobj==bobj
        n=bytearray(nc[ns[name]:ns[name]+len(nobj)]);b=bytearray(bc[bs[name]:bs[name]+len(bobj)])
        rels=[]
        for obj in (native_object,budget_object):
            lines=subprocess.check_output(['avr-objdump','-r','-j',section,str(obj)],text=True).splitlines()
            rels.append([line.split() for line in lines if re.match(r'^[0-9a-f]{8}\s+R_AVR_',line)])
        assert rels[0]==rels[1]
        addresses=0
        for offset,kind,value in rels[0]:
            if kind!='R_AVR_16':
                assert kind in ('R_AVR_7_PCREL','R_AVR_13_PCREL') and value.startswith(section+'+')
                continue
            assert value.startswith('.bss+0x'),(name,'Unexpected absolute target',value)
            offset=int(offset,16);addend=int(value.split('+')[1],16)
            for code,syms in ((n,ns),(b,bs)):
                assert int.from_bytes(code[offset:offset+2],'little')==(syms['spy_packed_rows']+addend)&65535
                opcode=int.from_bytes(code[offset-2:offset],'little')
                assert opcode&0xfe0f in (0x9000,0x9200) # LDS/STS second word only.
                code[offset:offset+2]=bytes(2)
            addresses+=1
        assert len(n)==len(nobj) and n==b,(name,'Changed fixed helper instructions')
        result[name]=dict(bytes=len(n),verified_sram_relocations=addresses,normalized_instruction_sha256=sha256(n).hexdigest())
    return result


def relocated_view(native_elf,budget_elf,budget_object):
    section='.text.spy_repeat_view_load';name='spy_repeat_view_load'
    ns,bs=symbols(native_elf),symbols(budget_elf);size=len(binary(budget_object,section));codes=[]
    for elf,syms in ((native_elf,ns),(budget_elf,bs)):
        text=binary(elf,'.text');codes.append(bytearray(text[syms[name]:syms[name]+size]))
    calls=0
    for line in subprocess.check_output(['avr-objdump','-r','-j',section,str(budget_object)],text=True).splitlines():
        if not re.match(r'^[0-9a-f]{8}\s+R_AVR_',line):continue
        offset,kind,target=line.split();offset=int(offset,16)
        if kind!='R_AVR_CALL':
            assert kind in ('R_AVR_7_PCREL','R_AVR_13_PCREL') and target.startswith(section+'+')
            continue
        assert target in ('SpiRamReadInto','SpiRamReadU16')
        for code,syms in zip(codes,(ns,bs)):
            first=int.from_bytes(code[offset:offset+2],'little');second=int.from_bytes(code[offset+2:offset+4],'little')
            assert first&0xfe0e==0x940e # Same four-clock CALL, not a relaxed RCALL.
            address=second|((first&1)<<16)|((first&0x1f0)<<13)
            assert address*2==syms[target]
            code[offset:offset+4]=bytes.fromhex('0e940000')
        calls+=1
    assert size==494 and len(codes[0])==size and codes[0]==codes[1] and calls==5
    return dict(bytes=size,verified_call_relocations=calls,normalized_instruction_sha256=sha256(codes[0]).hexdigest())


def main():
    directory=ROOT/'data/tests';reports={}
    for name in ('repeat-video','repeat-cadence','repeat-resident-budget','repeat-view','repeat-field-video'):
        report=json.loads((directory/name/'report.json').read_text());assert report['passed']
        assert all(h(ROOT/p)==v for p,v in report['sources'].items()),('Stale source',name)
        assert all(h(p)==v for p,v in report.get('dependencies',{}).items()),('Stale dependency',name)
        elf=directory/name/(name+'.elf');assert h(elf)==report['fixture_elf_sha256']
        uze=elf.with_suffix('.uze').read_bytes();program=binary(elf)
        assert uze[512:512+len(program)]==program
        assert uze[512+len(program):0xf200]==b'\xff'*(0xf200-512-len(program))
        assert uze[0xf200:]==(ROOT/'data/SpyVsSpy.dat').read_bytes()
        if name=='repeat-resident-budget':
            sections={p[0]:int(p[1]) for line in subprocess.check_output(['avr-size','-A',str(elf)],text=True).splitlines()
                      if len(p:=line.split())==3 and p[0].startswith('.')}
            # The conservative audit also counts the one-byte .data reservation
            # without CONTENTS, which objcopy does not emit into the cartridge.
            assert sections['.text']+sections.get('.data',0)==report['fixture_program_bytes']
            assert len(program)==sections['.text']<=report['fixture_program_bytes']
        if 'fixture_uze_sha256' in report:assert h(elf.with_suffix('.uze'))==report['fixture_uze_sha256']
        reports[name]=report
    video,cadence,budget,view,prepared=reports.values()
    assert video['profile_cases']==len(video['profiles'])==84
    assert [video[k] for k in ('hsync_clocks','prefix_clocks','draw_clocks')]==[159,75,1506]
    for row in video['profiles']:
        assert [row['entries'][k]['cycles'] for k in ('spy_packed_hsync','spy_packed_prefix','spy_packed_draw_line')]==[159,75,1506]
        assert row['draw_idle_cycles']==row['entries']['spy_packed_draw_line']['idle_cycles']
    assert video['native_field_rows']==5520 and video['beam_pixels']==1413120
    assert len(video['fields'])==24 and sum(r['unsupported_emphasis'] for r in video['fields'])==1
    assert video['free_receive_registers']==4 and video['receive_pointer_preserved'] and video['masks_preserved']
    assert cadence['explicit_and_repeat_packets_alternate'] and cadence['kernel_phase_cases']==192
    assert cadence['complete_fields']==8 and cadence['samples_checked']==2096 and len(cadence['fields'])==4
    assert [r['rendering_enabled'] for r in cadence['fields']]==[True,True,False,False]
    for row in cadence['fields']:
        assert row['field_clocks']==476840 and row['samples']==524 and row['sample_interval']==1820
        assert row['low_widths']==[68,142,774]
        assert h(directory/'repeat-cadence'/f"capture-{row['case']}.json")==row['capture_sha256']
    assert cadence['full_frame_mixer_cadence_qualified'] and cadence['kernel_registers_preserved']
    assert cadence['fixture_uze_sha256']==video['fixture_uze_sha256']
    assert h(directory/'repeat-video/profiles/fixture.uze')==video['fixture_uze_sha256']
    for row in video['fields']:
        assert h(directory/'repeat-video'/row['name']/'fixture.uze')==video['fixture_uze_sha256']
    assert h(directory/'repeat-cadence/run/fixture.uze')==cadence['fixture_uze_sha256']
    assert budget['direct_repeat_decoder_included'] and budget['repeat_shared_call_extra_stack_bytes']==2
    assert budget['raster_workspace_bytes']==278 and budget['metadata_cache_bytes']==96 and budget['sram_sections_disjoint']
    intervals=sorted(budget['sram_sections'].values())
    assert all(0x100<=s<e<=0x1100 for s,e in intervals) and all(a[1]<=b[0] for a,b in zip(intervals,intervals[1:]))
    allocated=sum(e-s for s,e in intervals)+sum(budget['excluded_caller_buffers'].values())
    assert allocated==budget['diagnostic_and_caller_sram_bytes']==3763
    assert budget['fixture_program_bytes']==61231 and budget['remaining_before_missing_code']==209
    assert budget['repeat_view_loader_included'] and budget['repeat_view_caller_scratch_bytes']==0
    protection=budget['relaxation'];assert protection['timed_objects_not_relaxed'] and not protection['relaxed_gameplay_execution_qualified']
    for row in protection['objects']:
        assert h(row['source'])==row['source_sha256'] and h(row['object'])==row['object_sha256']
        flags=int.from_bytes(Path(row['object']).read_bytes()[36:40],'little')
        assert flags==row['elf_flags'] and bool(flags&0x80)!=row['relaxation_disabled']
    fixed=next(r for r in protection['objects'] if Path(r['source']).name=='uzeboxVideoEngineCore.s')
    assert fixed['relaxation_disabled']
    original=Path(protection['crt_source']).read_bytes();crt=Path(protection['crt_fixed']).read_bytes()
    assert h(protection['crt_source'])==protection['crt_original_sha256'] and h(protection['crt_fixed'])==protection['crt_fixed_sha256']
    assert original[:36]==crt[:36] and original[40:]==crt[40:]
    assert int.from_bytes(crt[36:40],'little')==int.from_bytes(original[36:40],'little')&~0x80
    helpers=relocated_helpers(directory/'repeat-video/repeat-video.elf',directory/'repeat-resident-budget/repeat-resident-budget.elf',
                              directory/'repeat-video/obj/video.o',fixed['object'])
    assert view['valid_calls']==52 and view['error_calls']==780 and len(view['results'])==832
    assert view['view_bytes']==96 and view['caller_scratch_bytes']==0 and view['header_stack_bytes']==64
    assert view['raw_row_bytes_preserved']==278 and view['error_destination_unchanged'] and view['external_memory_unchanged']
    assert view['row_offsets_and_prefixes_validated'] and view['old_pending_stream_abandoned'] and not view['packet_contents_validated']
    valid=[r for r in view['results'] if not r['status']]
    assert {r['field'] for r in valid}=={0,1} and {r['cycles'] for r in valid}=={72148,72151}
    assert sum(r['name'].startswith('offset-') for r in view['results'])==241
    assert sum(r['name'].startswith('prefix-row-') for r in view['results'])==240
    assert sum(r['name'].startswith('prefix-value-') for r in view['results'])==255
    spi=next(r['source'] for r in protection['objects'] if Path(r['source']).name=='spiram.s')
    assert view['kernel_spiram_sha256']==h(spi)
    loader=next(r for r in protection['objects'] if Path(r['source']).name=='repeat_view.S')
    assert loader['relaxation_disabled']
    view_instructions=relocated_view(directory/'repeat-view/repeat-view.elf',directory/'repeat-resident-budget/repeat-resident-budget.elf',loader['object'])
    assert h(directory/'repeat-view/run/fixture.uze')==view['fixture_uze_sha256']
    assert prepared['native_preparation_calls']==46 and prepared['prepared_native_fields']==23 and prepared['beam_pixels']==67584
    assert prepared['rows_loaded_per_success']==2 and prepared['rows_checked_per_success']==6 and prepared['view_bytes']==96
    assert prepared['native_view_packet_palette_preparation'] and prepared['live_ppu_palette_deliberately_stale']
    assert len(prepared['results'])==46 and sum(r['unsupported_emphasis'] for r in prepared['results'])==2
    for row in prepared['results']:
        assert h(directory/'repeat-field-video'/row['name']/'fixture.uze')==prepared['fixture_uze_sha256']
    parent_path=directory/'packed-summary.json';parent=json.loads(parent_path.read_text());assert parent['passed']
    assert parent['qualification_makefile_sha256']==h(ROOT/'default/Makefile.packed')
    assert parent['reports']['sparse-repeat-frame/report.json']==h(directory/'sparse-repeat-frame/report.json')
    assert parent['repeat_field_rows']==5520 and parent['repeat_receiver_native_rows']==5520
    for row in video['fields']:
        assert parent['native_repeat_field_archives'][row['source']]==h(ROOT/row['source'])
    for row in prepared['results']:
        assert parent['native_repeat_field_archives'][row['source']]==h(ROOT/row['source'])
    current=directory/'stream-runtime/current-binding.json';binding=json.loads(current.read_text());assert binding['passed']
    assert parent['current_build_binding_sha256']==h(current)
    assert h(ROOT/'default/SpyVsSpy.uze')==binding['uze_sha256'] and h(ROOT/'default/SpyVsSpy.elf')==binding['current_elf_sha256']
    result=dict(passed=True,scope=__doc__,reports={n:h(directory/n/'report.json') for n in reports},
                profile_cases=84,native_beam_rows=5520,native_beam_pixels=1413120,skipped_unsupported_emphasis_cases=1,
                hsync_clocks=159,prefix_clocks=75,draw_clocks=1506,complete_fields_checked=8,continuous_samples_checked=2096,
                field_clocks=476840,sample_interval=1820,partial_program_bytes=61231,counted_sram_bytes=3763,
                bytes_before_missing_program_code=209,bytes_before_final_services_and_stack=333,repeat_extra_stack_bytes=2,
                tested_resident_helpers=helpers,free_receive_registers=4,receive_pointer_preserved=True,
                view_loader_cases=832,view_caller_scratch_bytes=0,view_header_stack_bytes=64,view_load_cycle_range=[72148,72151],
                tested_resident_view_loader=view_instructions,native_field_preparation_calls=46,native_prepared_beam_pixels=67584,
                raw_pipeline_summary_sha256=h(parent_path),current_build_binding_sha256=h(current),normal_uze_sha256=binding['uze_sha256'],
                qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),tool_sha256=h(Path(__file__)),
                direct_repeat_packet_decoding_implemented=True,active_spi_streaming_implemented=False,source_cadence_qualified=False,
                physical_nes_geometry_qualified=False,gameplay_integrated=False,uzenet_implemented=False,production_deadline_qualified=False)
    write_if_changed(directory/'repeat-video-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: direct repeat pixels, continuous mixer cadence, resident helper instructions and partial allocation')


if __name__=='__main__':main()
