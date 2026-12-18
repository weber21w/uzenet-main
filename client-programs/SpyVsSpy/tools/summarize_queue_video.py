#!/usr/bin/env python3
"""Bind queue-to-pixel handoff, full-field mixing and actual resident instructions.

The test consumes three native-prepared rows and retains the last on underrun.
Active reception is disabled in this prepared-row suite; separate suites check it.
"""
from hashlib import sha256
import json
from pathlib import Path
import re
import subprocess
from summarize_repeat_video import binary,symbols
from summarize_row_queue import instructions as queue_instructions
from rom import ROOT,write_if_changed


def h(p):
    return sha256(Path(p).read_bytes()).hexdigest()


def raster_instructions(native,resident,obj,names=None,field=True,regions=None,field_name="spy_video_queue"):
    ns,rs,os = symbols(native),symbols(resident),symbols(obj)
    nt,rt = binary(native,'.text'),binary(resident,'.text')
    if names is None:
        names = ('spy_packed_hsync','spy_packed_prefix','spy_packed_draw_line','spy_queue_arm')
    windows = [(n,'.text.'+n,0,len(binary(obj,'.text.'+n))) for n in names]
    # The mode's .text body ends immediately before the kernel's compare-B ISR.
    if field:
        size = os['__vector_13']-os[field_name]
        assert ns['__vector_13']-ns[field_name] == rs['__vector_13']-rs[field_name] == size
        windows.append((field_name,'.text',os[field_name],size))
    def address(syms,value):
        target,_,offset = value.partition('+')
        offset = int(offset,16) if offset else 0
        if target == '.bss':
            # The isolated arming fixture has a different reservation layout.
            # Resolve named regions semantically before the shared row-relative
            # kernel fallback, so cross-fixture checks verify actual targets.
            for symbol,length in (regions if regions is not None else (('spy_row_queue_state',13),('spy_queue_stream_left',1),('spy_packed_palrow',16),('spy_packed_rows',384))):
                if symbol in os and os[symbol] <= offset < os[symbol]+length:
                    return syms[symbol]+offset-os[symbol]
            return syms['spy_packed_rows']+offset-os['spy_packed_rows']
        if target == '.text':
            return syms['InitializeVideoMode']+offset-os['InitializeVideoMode']
        target = target.removeprefix('.text.')
        return syms[target]+offset
    result = {}
    for name,section,start,size in windows:
        codes = [bytearray(text[syms[name]:syms[name]+size]) for text,syms in ((nt,ns),(rt,rs))]
        counts = {}
        for line in subprocess.check_output(['avr-objdump','-r','-j',section,str(obj)],text=True).splitlines():
            if not re.match(r'^[0-9a-f]{8}\s+R_AVR_',line):
                continue
            offset,kind,value = line.split()
            offset = int(offset,16)-start
            if not 0 <= offset < size:
                continue
            for code,syms in zip(codes,(ns,rs)):
                expected = address(syms,value)
                opcode = int.from_bytes(code[offset:offset+2],'little')
                if kind == 'R_AVR_16':
                    assert int.from_bytes(code[offset:offset+2],'little') == expected & 65535
                    preceding = int.from_bytes(code[offset-2:offset],'little')
                    assert preceding & 0xfe0f in (0x9000,0x9200)
                    code[offset:offset+2] = bytes(2)
                elif kind == 'R_AVR_CALL':
                    assert opcode & 0xfe0e == 0x940e
                    target = int.from_bytes(code[offset+2:offset+4],'little') | ((opcode & 1) << 16) | ((opcode & 0x1f0) << 13)
                    assert target*2 == expected
                    code[offset:offset+4] = bytes.fromhex('0e940000')
                elif kind in ('R_AVR_LO8_LDI_NEG','R_AVR_HI8_LDI_NEG'):
                    immediate = ((opcode >> 4) & 0xf0) | (opcode & 15)
                    value16 = (-expected) & 65535
                    assert immediate == ((value16 >> 8) if kind == 'R_AVR_HI8_LDI_NEG' else value16 & 255)
                    assert opcode & 0xf000 == (0x4000 if kind == 'R_AVR_HI8_LDI_NEG' else 0x5000)
                    code[offset:offset+2] = (opcode & 0xf0f0).to_bytes(2,'little')
                elif kind in ('R_AVR_LO8_LDI','R_AVR_HI8_LDI'):
                    immediate = ((opcode >> 4) & 0xf0) | (opcode & 15)
                    value16 = expected & 65535
                    assert immediate == (value16 >> 8 if kind == 'R_AVR_HI8_LDI' else value16 & 255)
                    assert opcode & 0xf000 == 0xe000
                    code[offset:offset+2] = (opcode & 0xf0f0).to_bytes(2,'little')
                else:
                    if kind == 'R_AVR_13_PCREL':
                        assert opcode & 0xf000 in (0xc000,0xd000)
                        relative = opcode & 0xfff
                        if relative & 0x800:
                            relative -= 4096
                        mask = 0xf000
                    else:
                        assert kind == 'R_AVR_7_PCREL' and opcode & 0xfc00 in (0xf000,0xf400)
                        relative = (opcode >> 3) & 127
                        if relative & 64:
                            relative -= 128
                        mask = 0xfc07
                    assert syms[name]+offset+2+relative*2 == expected, (name,kind,offset,value)
                    code[offset:offset+2] = (opcode & mask).to_bytes(2,'little')
            counts[kind] = counts.get(kind,0)+1
        assert len(codes[0]) == size and codes[0] == codes[1], (name,'Changed timed instructions')
        result[name] = dict(bytes=size,verified_relocations=counts,normalized_instruction_sha256=sha256(codes[0]).hexdigest())
    return result


def main():
    root = ROOT/'data/tests'
    reports = {}
    for name in ('queue-video','queue-cadence','queue-video-resident-budget'):
        path = root/name/'report.json'
        report = json.loads(path.read_text())
        assert report['passed'] and all(h(ROOT/p) == v for p,v in report['sources'].items())
        assert all(h(p) == v for p,v in report.get('dependencies',{}).items())
        reports[name] = report
        if name == 'queue-video-resident-budget':
            continue
        elf = root/name/(name+'.elf')
        assert h(elf) == report['fixture_elf_sha256']
        uze = elf.with_suffix('.uze')
        assert h(uze) == report['fixture_uze_sha256']
        program = binary(elf)
        raw = uze.read_bytes()
        assert raw[512:512+len(program)] == program
        assert raw[512+len(program):0xf200] == b'\xff'*(0xf200-512-len(program))
        assert raw[0xf200:] == (ROOT/'data/SpyVsSpy.dat').read_bytes()
    video,cadence,budget = reports.values()
    assert video['native_preparations'] == len(video['results']) == 46 and video['beam_pixels'] == 90112
    assert video['preloaded_packets'] == 3 and video['packet_storage_bytes'] == 384 and video['queue_state_bytes'] == 13
    assert video['peek_placed_between_pixel_writes'] and video['native_spi_queue_slots_feed_raster']
    assert video['ownership_and_underrun_verified'] and sum(r['unsupported_emphasis'] for r in video['results']) == 2
    for row in video['results']:
        assert h(root/'queue-video'/row['name']/'fixture.uze') == video['fixture_uze_sha256']
        assert row['rows'] == (0 if row['unsupported_emphasis'] else 8)
    assert cadence['kernel_phase_cases'] == len(cadence['phases']) == 192
    assert cadence['complete_fields'] == 8 and cadence['samples_checked'] == 2096
    assert [r['rendering_enabled'] for r in cadence['fields']] == [True,True,False,False]
    for row in cadence['fields']:
        assert row['field_clocks'] == 476840 and row['sample_interval'] == 1820 and row['samples'] == 524
        assert row['low_widths'] == [68,142,774]
        assert h(root/'queue-cadence'/f"capture-{row['case']}.json") == row['capture_sha256']
    assert video['fixture_uze_sha256'] == cadence['fixture_uze_sha256']
    assert h(root/'queue-cadence/run/fixture.uze') == cadence['fixture_uze_sha256']
    native = root/'queue-video/queue-video.elf'
    obj = root/'queue-video/obj/video.o'
    proofs = {}
    for candidate in budget['candidates']:
        elf = root/candidate['name']/(candidate['name']+'.elf')
        assert h(elf) == candidate['elf_sha256'] and not candidate['packaged']
        syms = symbols(elf)
        assert set(candidate['roots']) <= set(syms)
        assert syms['spy_pair_row2']-syms['spy_packed_rows'] == 256
        assert syms['spy_packed_palrow']-syms['spy_packed_rows'] == 384
        assert syms['spy_packed_audio']-syms['spy_packed_rows'] == 406
        assert syms['spy_repeat_rx_pointer'] == syms['spy_row_queue_state']+10
        sections = {p[0]:int(p[1]) for line in subprocess.check_output(['avr-size','-A',str(elf)],text=True).splitlines()
                    if len(p:=line.split()) == 3 and p[0].startswith('.')}
        assert sections['.text']+sections.get('.data',0) == candidate['program_bytes']
        ranges = sorted(candidate['sram_sections'].values())
        assert all(0x100 <= s < e <= 0x1100 for s,e in ranges)
        assert all(a[1] <= b[0] for a,b in zip(ranges,ranges[1:]))
        assert sum(e-s for s,e in ranges)+sum(budget['excluded_caller_buffers'].values()) == 3905
        assert candidate['remaining_before_services_and_stack'] == 191
        for record in candidate['relaxation']['objects']:
            assert h(record['source']) == record['source_sha256'] and h(record['object']) == record['object_sha256']
            flags = int.from_bytes(Path(record['object']).read_bytes()[36:40],'little')
            assert flags == record['elf_flags'] and bool(flags & 0x80) != record['relaxation_disabled']
        core = next(r for r in candidate['relaxation']['objects'] if Path(r['source']).name == 'uzeboxVideoEngineCore.s')
        assert core['relaxation_disabled']
        core_proof = raster_instructions(native,elf,obj)
        # Native-tested generic operations remain present for inactive service.
        queue = next(r for r in candidate['relaxation']['objects'] if Path(r['source']).name == 'row_queue.S')
        fill = next(r for r in candidate['relaxation']['objects'] if Path(r['source']).name == 'row_queue_fill.S')
        assert queue['relaxation_disabled'] and fill['relaxation_disabled']
        qproof = queue_instructions(root/'row-queue/row-queue.elf',elf,queue['object'])
        fproof = queue_instructions(root/'row-queue-fill/row-queue-fill.elf',elf,fill['object'],('spy_row_queue_fill',))
        proofs[candidate['name']] = dict(raster=core_proof,queue=qproof,fill=fproof)
    retained,modern = budget['candidates']
    assert retained['program_bytes'] == 62263 and not retained['program_fits']
    assert modern['program_bytes'] == 60441 and modern['remaining_before_missing_code'] == 999
    assert len(modern['removed_roots']) == 5 and modern['program_fits']
    assert proofs[retained['name']] == proofs[modern['name']]
    parent_path = root/'row-queue-summary.json'
    parent = json.loads(parent_path.read_text())
    assert parent['passed'] and parent['qualification_makefile_sha256'] == h(ROOT/'default/Makefile.packed')
    current_path = root/'stream-runtime/current-binding.json'
    current = json.loads(current_path.read_text())
    assert current['passed'] and h(current_path) == parent['current_build_binding_sha256']
    assert h(ROOT/'default/SpyVsSpy.uze') == current['uze_sha256']
    packed = json.loads((root/'packed-summary.json').read_text())
    for row in video['results']:
        assert h(ROOT/row['source']) == packed['native_repeat_field_archives'][row['source']]
    result = dict(passed=True,scope=__doc__,reports={name:h(root/name/'report.json') for name in reports},
        native_preparations=46,beam_pixels=90112,kernel_phase_cases=192,complete_fields=8,continuous_pwm_samples=2096,
        sample_interval=1820,field_clocks=476840,packet_storage_bytes=384,queue_state_bytes=13,
        tested_resident_instructions=proofs,retained_program_bytes=62263,v2_only_candidate_program_bytes=60441,
        v2_only_candidate_remaining_before_missing_code=999,counted_sram_before_final_services_and_stack=3905,
        remaining_before_final_services_and_stack=191,parent_queue_summary_sha256=h(parent_path),
        current_build_binding_sha256=h(current_path),normal_uze_sha256=current['uze_sha256'],
        qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),tool_sha256=h(Path(__file__)),
        pixel_time_peek_commit_integrated=True,native_prepared_queue_slots_feed_pixels=True,
        active_prefix_arming_implemented=True,active_prefix_arming_exercised=False,
        active_publication_implemented=True,active_publication_exercised=False,
        all_scene_streaming_qualified=False,
        full_game_fit_qualified=False,physical_geometry_qualified=False,physical_board_qualified=False,
        source_audio_controls_qualified=False,gameplay_integrated=False,uzenet_implemented=False)
    write_if_changed(root/'queue-video-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: native queue-to-pixel handoff, continuous mixing and resident raster/ownership instructions')


if __name__ == '__main__':
    main()
