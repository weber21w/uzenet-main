#!/usr/bin/env python3
"""Bind bounded active SPI bytes, pixels, mixer cadence and partial residency.

Incoming data fills a separate buffer. It does not feed row publication or
replace the debugger-installed display rows; complete streaming remains open.
"""
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from repeat_frame_format import rows as field_rows
from summarize_repeat_video import binary,relocated_helpers
from rom import ROOT,write_if_changed


def h(p):return sha256(Path(p).read_bytes()).hexdigest()


def main():
    root=ROOT/'data/tests';reports={}
    for name in ('repeat-rx-video','repeat-rx-cadence','repeat-rx-resident-budget'):
        r=json.loads((root/name/'report.json').read_text());assert r['passed']
        assert all(h(ROOT/p)==v for p,v in r['sources'].items()),('Stale source',name)
        assert all(h(p)==v for p,v in r.get('dependencies',{}).items()),('Stale dependency',name)
        elf=root/name/(name+'.elf');assert h(elf)==r['fixture_elf_sha256']
        uze=elf.with_suffix('.uze').read_bytes();program=binary(elf)
        assert uze[512:512+len(program)]==program and uze[0xf200:]==(ROOT/'data/SpyVsSpy.dat').read_bytes()
        assert uze[512+len(program):0xf200]==b'\xff'*(0xf200-512-len(program))
        if 'fixture_uze_sha256' in r:assert h(elf.with_suffix('.uze'))==r['fixture_uze_sha256']
        if name=='repeat-rx-resident-budget':
            sizes={p[0]:int(p[1]) for line in subprocess.check_output(['avr-size','-A',str(elf)],text=True).splitlines()
                   if len(p:=line.split())==3 and p[0].startswith('.')}
            assert sizes['.text']+sizes.get('.data',0)==r['fixture_program_bytes'] and len(program)==sizes['.text']
        reports[name]=r
    video,cadence,budget=reports.values()
    assert video['profile_cases']==len(video['profiles'])==465
    assert video['invalid_capacities']==[129,255] and video['bounded_receive_capacity']==128
    assert video['hsync_clocks']==159 and video['prefix_clocks']==75 and video['draw_clocks']==1506
    exhaustive=[]
    for row in video['profiles']:
        name=row['name'];n=row['capacity'];repeat=0 if name.startswith('legacy-') else (0xfffefffe if name.startswith('repeat-colored-') else int(name.split('-')[1],16))
        expected=[29+c*46+t for c in range(31) if repeat>>(c+1)&1 for t in (14,32)][:n]
        draw=row['entries']['spy_packed_draw_line']
        assert [row['entries'][k]['cycles'] for k in ('spy_packed_hsync','spy_packed_prefix','spy_packed_draw_line')]==[159,75,1506]
        assert draw['spi_read_clocks']==expected and draw['received_bytes']==len(expected)
        assert all(b-a>=18 for a,b in zip(expected,expected[1:]))
        assert row['draw_idle_cycles']==draw['idle_cycles']
        if '-all-capacity-' in name:exhaustive.append(n)
    assert sorted(exhaustive)==list(range(129))
    assert video['native_field_rows']==5520 and video['beam_pixels']==1413120 and len(video['fields'])==24
    assert sum(r['unsupported_emphasis'] for r in video['fields'])==1
    for row in video['fields']:
        assert h(root/'repeat-rx-video'/row['name']/'fixture.uze')==video['fixture_uze_sha256']
        if row['unsupported_emphasis']:continue
        packets=[p for p,pal in field_rows((ROOT/row['source']).read_bytes(),2)]
        expected=sum(min((y*37+11)%129,2*int.from_bytes(p[8:12],'little').bit_count()) if p[:4]==b'\xff'*4 else 0 for y,p in enumerate(packets))
        assert row['received_bytes']==expected and row['rows']==240
    assert video['active_spi_shadow_reception_implemented'] and not video['received_rows_feed_raster']
    assert cadence['active_spi_shadow_reception_implemented'] and cadence['explicit_and_repeat_packets_alternate']
    assert cadence['kernel_phase_cases']==192 and cadence['complete_fields']==8 and cadence['samples_checked']==2096
    assert [r['rendering_enabled'] for r in cadence['fields']]==[True,True,False,False]
    assert [r['received_bytes'] for r in cadence['fields']]==[127,128,0,0]
    for row in cadence['fields']:
        assert row['sample_interval']==1820 and row['field_clocks']==476840 and row['samples']==524 and row['low_widths']==[68,142,774]
        assert h(root/'repeat-rx-cadence'/f"capture-{row['case']}.json")==row['capture_sha256']
    assert video['fixture_uze_sha256']==cadence['fixture_uze_sha256']
    assert h(root/'repeat-rx-video/profiles/fixture.uze')==video['fixture_uze_sha256']
    assert h(root/'repeat-rx-cadence/run/fixture.uze')==cadence['fixture_uze_sha256']
    assert budget['receiver_buffer_bytes']==128 and budget['receiver_state_bytes']==3 and budget['receiver_shadow_only']
    ranges=sorted(budget['sram_sections'].values());assert all(0x100<=s<e<=0x1100 for s,e in ranges)
    assert all(a[1]<=b[0] for a,b in zip(ranges,ranges[1:]))
    counted=sum(e-s for s,e in ranges)+sum(budget['excluded_caller_buffers'].values())
    assert counted==budget['diagnostic_and_caller_sram_bytes']==3895
    assert budget['fixture_program_bytes']==61419 and budget['remaining_before_missing_code']==21
    assert budget['remaining_before_final_services_and_stack']==201 and budget['raster_workspace_bytes']==278
    for row in budget['relaxation']['objects']:
        assert h(row['source'])==row['source_sha256'] and h(row['object'])==row['object_sha256']
        assert int.from_bytes(Path(row['object']).read_bytes()[36:40],'little')==row['elf_flags']
        assert bool(row['elf_flags']&0x80)!=row['relaxation_disabled']
    fixed=next(r for r in budget['relaxation']['objects'] if Path(r['source']).name=='uzeboxVideoEngineCore.s');assert fixed['relaxation_disabled']
    protection=budget['relaxation'];original=Path(protection['crt_source']).read_bytes();crt=Path(protection['crt_fixed']).read_bytes()
    assert h(protection['crt_source'])==protection['crt_original_sha256'] and h(protection['crt_fixed'])==protection['crt_fixed_sha256']
    assert original[:36]==crt[:36] and original[40:]==crt[40:]
    assert int.from_bytes(crt[36:40],'little')==int.from_bytes(original[36:40],'little')&~0x80
    helpers=relocated_helpers(root/'repeat-rx-video/repeat-rx-video.elf',root/'repeat-rx-resident-budget/repeat-rx-resident-budget.elf',
                              root/'repeat-rx-video/obj/video.o',fixed['object'])
    old_path=root/'repeat-video-summary.json';old=json.loads(old_path.read_text());assert old['passed']
    assert old['qualification_makefile_sha256']==h(ROOT/'default/Makefile.packed')
    parent=json.loads((root/'packed-summary.json').read_text());assert parent['passed']
    for row in video['fields']:assert parent['native_repeat_field_archives'][row['source']]==h(ROOT/row['source'])
    capacity_path=root/'repeat-rx-capacity.json';capacity=json.loads(capacity_path.read_text());assert capacity['passed']
    assert all(h(ROOT/p)==v for p,v in capacity['sources'].items())
    assert capacity['fields_failing_optimistic_deadline']==19 and not capacity['full_field_streaming_qualified']
    current_path=root/'stream-runtime/current-binding.json';current=json.loads(current_path.read_text());assert current['passed']
    assert old['current_build_binding_sha256']==h(current_path)
    assert h(ROOT/'default/SpyVsSpy.uze')==current['uze_sha256'] and h(ROOT/'default/SpyVsSpy.elf')==current['current_elf_sha256']
    result=dict(passed=True,scope=__doc__,reports={n:h(root/n/'report.json') for n in reports},profile_cases=465,
                exhaustive_capacities=129,native_beam_rows=5520,native_beam_pixels=1413120,
                profile_received_bytes=sum(r['entries']['spy_packed_draw_line']['received_bytes'] for r in video['profiles']),
                native_row_received_bytes=sum(r.get('received_bytes',0) for r in video['fields']),cadence_received_bytes=255,
                hsync_clocks=159,prefix_clocks=75,draw_clocks=1506,complete_fields_checked=8,continuous_samples_checked=2096,
                field_clocks=476840,sample_interval=1820,receiver_buffer_bytes=128,receiver_state_bytes=3,
                partial_program_bytes=61419,counted_sram_bytes=counted,remaining_before_missing_code=21,
                remaining_before_final_services_and_stack=201,tested_resident_helpers=helpers,
                parent_repeat_summary_sha256=h(old_path),capacity_analysis_sha256=h(capacity_path),fields_failing_repeat_only_deadline=19,
                current_build_binding_sha256=h(current_path),normal_uze_sha256=current['uze_sha256'],
                qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),tool_sha256=h(Path(__file__)),
                active_spi_shadow_reception_implemented=True,received_rows_feed_raster=False,full_field_streaming_implemented=False,
                source_cadence_qualified=False,gameplay_integrated=False,uzenet_implemented=False,full_game_allocation_qualified=False)
    write_if_changed(root/'repeat-rx-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: bounded active SPI bytes, native pixels, continuous mixing and partial resident allocation')


if __name__=='__main__':main()
