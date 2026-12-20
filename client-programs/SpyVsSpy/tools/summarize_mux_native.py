#!/usr/bin/env python3
"""Bind native dictionary, source-to-plan production and continuous scanout.

The shared-cache path now takes only original ROM/CPU/PPU inputs. Seven corpus
fields still need native streaming allocation and all preparation remains cold.
This does not qualify full game fit, gameplay scheduling/audio, hardware or
rollback. The normal static-room executable is unchanged.
"""
from hashlib import sha256
import json
from pathlib import Path
import re
import struct
import subprocess
import zlib
from audit_mux_plan import package
from check_mux_native_plan import dictionary,DICT_BASE,DICT_END
from mux_shared_format import shared_plan
from rom import ROOT,source_rom,write_if_changed
from summarize_queue_video import raster_instructions
from summarize_repeat_video import binary,symbols


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def background_wrapper_proof(cold,video,obj):
    # R_AVR_CALL is also the relocation used for an absolute JMP. The older
    # raster verifier accepts CALL only; keep its historical checks unchanged.
    name = 'spy_mux_background_row'
    section = '.text.'+name
    size = len(binary(obj,section))
    outputs = []
    counts = {}
    relocations = []
    for line in subprocess.check_output(['avr-objdump','-r','-j',section,str(obj)],text=True).splitlines():
        if re.match(r'^[0-9a-f]{8}\s+R_AVR_',line):
            at,kind,value = line.split()
            relocations.append((int(at,16),kind,value))
            counts[kind] = counts.get(kind,0)+1
    assert counts == {'R_AVR_CALL':2,'R_AVR_7_PCREL':1}
    for elf in (cold,video):
        syms = symbols(elf)
        code = bytearray(binary(elf,'.text')[syms[name]:syms[name]+size])
        for at,kind,value in relocations:
            opcode = int.from_bytes(code[at:at+2],'little')
            if kind == 'R_AVR_CALL':
                form = opcode & 0xfe0e
                assert form in (0x940e,0x940c)
                assert (value=='spy_direct_split') == (form==0x940c)
                target = int.from_bytes(code[at+2:at+4],'little') | ((opcode&1)<<16) | ((opcode&0x1f0)<<13)
                assert target*2 == syms[value]
                code[at:at+4] = form.to_bytes(2,'little')+bytes(2)
            else:
                assert kind=='R_AVR_7_PCREL' and value.startswith(section+'+')
                assert opcode&0xfc00 in (0xf000,0xf400)
                relative = opcode>>3&127
                if relative&64: relative-=128
                assert at+2+relative*2 == int(value.split('+')[1],16)
        outputs.append(code)
    assert outputs[0] == outputs[1] and len(outputs[0]) == size
    return {name:dict(bytes=size,verified_relocations=counts,normalized_instruction_sha256=sha256(outputs[0]).hexdigest())}


def main():
    root = ROOT/'data/tests'
    reports = {}
    programs = {}
    for name in ('mux-dictionary','mux-native-plan','mux-native-video'):
        path = root/name/'report.json'
        report = json.loads(path.read_text())
        assert report['passed'] and all(h(ROOT/p) == v for p,v in report['sources'].items())
        assert all(h(p) == v for p,v in report.get('dependencies',{}).items())
        assert all(h(p) == v for p,v in report['bindings'].items())
        assert h(source_rom()) == report['rom_sha256']
        elf = root/name/(name+'.elf')
        assert h(elf) == report['fixture_elf_sha256']
        raw,code = elf.with_suffix('.uze').read_bytes(),binary(elf)
        assert len(code) == struct.unpack_from('<I',raw,8)[0] <= 61440
        assert raw[512:512+len(code)] == code and zlib.crc32(code) == struct.unpack_from('<I',raw,334)[0]
        assert raw[512+len(code):0xf200] == b'\xff'*(0xf200-512-len(code))
        assert raw[0xf200:] == (ROOT/'data/SpyVsSpy.dat').read_bytes()
        assert struct.unpack_from('<I',raw,405)[0] == len(raw)-0xf200
        assert h(elf.with_suffix('.uze')) == h(root/name/'run/fixture.uze') == report['fixture_uze_sha256']
        programs[name] = len(code)
        reports[name] = report
    dic,cold,video = reports.values()
    assert dic['cases'] == len(dic['results']) == 48
    assert (dic['admitted'],dic['malformed_rejections'],dic['capacity_rejections']) == (21,19,8)
    for row in dic['results']:
        assert h(ROOT/row['input_file']) == row['input_sha256']
    exact, = [r for r in dic['results'] if r['name']=='exact-1536-repeated-to-8192']
    assert exact['status'] == 0 and exact['used_cache_bytes'] == 1536
    assert cold['cases'] == len(cold['results']) == video['cases'] == len(video['results']) == 24
    assert cold['native_calls'] == 48 and cold['admitted'] == 17 and cold['capacity_rejections'] == 7
    assert video['native_fields'] == 32 and video['native_pixel_checks'] == 1966080
    assert video['capacity_rejections'] == 7 and video['emphasis_rejections'] == 1
    field_rows = {r['name']:r for r in video['results']}
    for row in cold['results']:
        other = field_rows[row['name']]
        assert h(ROOT/row['source']) == row['source_sha256'] == other['source_sha256']
        assert h(ROOT/row['snapshot']) == row['snapshot_sha256']
        chosen = shared_plan((ROOT/row['source']).read_bytes())
        assert chosen['admitted'] == row['admitted'] == other['admitted']
        if not chosen['admitted']:
            assert row['status'] == other['native_status'] == 2 and other['native_fields'] == 0
            continue
        gold = bytearray(package((ROOT/row['source']).read_bytes(),chosen))
        gold[4] = 2
        assert (ROOT/row['plan_file']).read_bytes() == (ROOT/other['plan_file']).read_bytes() == gold
        assert h(ROOT/row['plan_file']) == row['plan_sha256'] == other['plan_sha256']
        dg,used,unique = dictionary((ROOT/row['snapshot']).read_bytes())
        assert sha256(dg).hexdigest() == row['dictionary_sha256']
        assert row['used_cache_bytes'] == other['used_cache_bytes'] == used
        assert row['unique_rows'] == other['unique_rows'] == unique
        assert other['native_fields'] == (0 if other['unsupported_emphasis'] else 2)
        if other['native_fields']:
            assert other['line_clocks'] == 1820 and other['field_clocks'] == 476840
            assert other['cache_resets_after_startup'] == 0 and not other['host_row_updates']
    # Verify that cold and raster-linked builds execute the same producer
    # bodies despite relocating the OAM window into the cold palette tables.
    proof_dir = root/'mux-native-video/proof'
    proof_dir.mkdir(exist_ok=True)
    cold_elf = root/'mux-native-plan/mux-native-plan.elf'
    video_elf = root/'mux-native-video/mux-native-video.elf'
    alias = proof_dir/'video-oam-symbol.elf'
    subprocess.run(['avr-objcopy','--add-symbol','spy_sparse_oam=0x800100',str(video_elf),str(alias)],check=True)
    assert binary(alias,'.text') == binary(video_elf,'.text')
    proofs = {}
    for stem in ('mux_native_field','mux_dictionary','mux_foreground','mux_background_row','mux_interleave','sparse_oam_line'):
        source = ROOT/'src'/(stem+'.S')
        obj = proof_dir/(stem+'.o')
        subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-g','-x','assembler-with-cpp','-c',str(source),'-o',str(obj)],
            cwd=ROOT/'default',check=True)
        if stem=='mux_background_row':
            proofs.update(background_wrapper_proof(cold_elf,alias,obj))
        else:
            proofs.update(raster_instructions(cold_elf,alias,obj,('spy_'+stem,),False,(('spy_sparse_oam',256),)))
    vs,cs = symbols(video_elf),symbols(cold_elf)
    assert vs['mux_palette_bands'] == 0x800100 and vs['spy_packed_audio'] == 0x800200
    assert vs['mux_fg_cache'] == cs['mux_prepare_workspace'] == 0x800400
    assert vs['mux_lut'] == cs['mux_prepare_lut'] == 0x800b00
    assert cs['_end'] == 0x801000 and vs['__bss_end'] <= 0x800400
    previous_path = root/'mux-producer-summary.json'
    previous = json.loads(previous_path.read_text())
    assert previous['passed'] and previous['qualification_makefile_sha256'] == h(ROOT/'default/Makefile.packed')
    current_path = root/'stream-runtime/current-binding.json'
    current = json.loads(current_path.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze') == current['uze_sha256']
    result = dict(passed=True,scope=__doc__,tool_sha256=h(Path(__file__)),
        reports={name:h(root/name/'report.json') for name in reports},program_bytes=programs,
        qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),preceding_summary_sha256=h(previous_path),
        dictionary_cases=48,malformed_dictionary_rejections=19,dictionary_capacity_rejections=8,
        source_cases=24,cold_native_calls=48,shared_plans=17,native_streaming_required_cases=7,
        continuous_native_fields=32,native_pixel_checks=1966080,emphasis_rejections=1,
        dictionary_spi_base=DICT_BASE,dictionary_spi_end=DICT_END,
        same_cold_and_raster_producer_instructions=proofs,reference_alias_text_unchanged=True,
        native_dictionary_implemented=True,native_shared_field_planner_implemented=True,
        native_source_to_plan_and_raster_qualified=True,host_plans_supplied=False,
        native_streaming_fallback_implemented=False,all_source_inputs_qualified=False,
        incremental_preparation_implemented=False,production_deadline_qualified=False,full_game_fit_qualified=False,
        source_audio_controls_qualified=False,physical_board_qualified=False,gameplay_integrated=False,uzenet_implemented=False,
        current_build_binding_sha256=h(current_path),normal_uze_sha256=current['uze_sha256'])
    write_if_changed(root/'mux-native-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: native original-input planning and 32 continuous fields; streaming fallback/gameplay remain open')


if __name__ == '__main__':
    main()
