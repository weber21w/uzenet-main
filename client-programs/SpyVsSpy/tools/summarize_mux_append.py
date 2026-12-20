#!/usr/bin/env python3
"""Bind isolated guard refills and append-only native foreground updates.

Unused cache storage is appended; exhausted/streaming cases rebuild completely.
This first allocator has no reclamation/deduplication or live timing guarantee.
The deployable game still stops at room setup; gameplay/audio/network work stays
unfinished. Candidate data is SPI RAM, never executable overlays or SD files.
"""
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import zlib
from check_mux_append_retained import verify
from rom import ROOT,source_rom,write_if_changed
from summarize_queue_video import raster_instructions
from summarize_repeat_video import binary,symbols
from summarize_sparse_cell import compiled_section
from unittest.mock import patch
import re


def h(path):return sha256(Path(path).read_bytes()).hexdigest()


def prefill_instructions(cold,video,obj):
    name='spy_mux_unique_prefill_read';section='.text.'+name
    original=bytearray(binary(obj,section));digests=[]
    rels=[l.split() for l in subprocess.check_output(['avr-objdump','-r','-j',section,str(obj)],text=True).splitlines()
          if re.match(r'^[0-9a-f]{8}\s+R_AVR_',l)]
    for elf in (cold,video):
        syms=symbols(elf);data=binary(elf,'.text');code=bytearray(data[syms[name]:syms[name]+len(original)]);source=original.copy()
        for at,kind,value in rels:
            at=int(at,16);target,_,add=value.partition('+');expected=syms[target.removeprefix('.text.')]+(int(add,16) if add else 0)
            actual_op=int.from_bytes(code[at:at+2],'little');source_op=int.from_bytes(source[at:at+2],'little')
            if kind=='R_AVR_CALL':
                assert actual_op&0xfe0e==source_op&0xfe0e in (0x940c,0x940e)
                address=int.from_bytes(code[at+2:at+4],'little')|((actual_op&1)<<16)|((actual_op&0x1f0)<<13)
                assert address*2==expected
                norm=(source_op&0xfe0e).to_bytes(2,'little')+bytes(2);code[at:at+4]=source[at:at+4]=norm
            else:
                assert kind=='R_AVR_7_PCREL' and actual_op&0xfc07==source_op&0xfc07
                relative=(actual_op>>3)&127
                if relative&64:relative-=128
                assert syms[name]+at+2+relative*2==expected
                norm=(source_op&0xfc07).to_bytes(2,'little');code[at:at+2]=source[at:at+2]=norm
        assert code==source;digests.append(sha256(code).hexdigest())
    assert digests[0]==digests[1]
    return dict(bytes=len(original),normalized_instruction_sha256=digests[0],fixed_instruction_bits_match_source=True)


def instruction_bindings(root):
    cold=root/'mux-append-retained/mux-append-retained.elf'
    video=root/'mux-append-video/mux-append-video.elf'
    prior=root/'mux-retained-plan/mux-retained-plan.elf'
    directory=root/'mux-append-video/proof';directory.mkdir(exist_ok=True)
    proofs={}
    for stem,names,reference,target in (
        ('mux_guard_plan',('spy_mux_guard_plan',),cold,video),
        ('mux_append_retained',('spy_mux_append_retained_field','spy_mux_build_guard_retained_field','spy_mux_increment_retained_field'),cold,video),
        ('mux_unique_stream',('spy_mux_unique_aliases','spy_mux_unique_init','spy_mux_unique_target_length','spy_mux_unique_pointer','spy_mux_unique_overlaps'),cold,video),
        ('mux_unique_field',('spy_mux_unique_fallback','spy_mux_unique_retained_field'),cold,video),
        ('mux_unique_init_core',('spy_mux_unique_init_core',),cold,video),
        ('mux_retained_field',('spy_mux_retained_foreground','spy_mux_retained_shared','spy_mux_retained_field'),prior,cold),
        ('mux_interleave',('spy_mux_interleave',),prior,cold),
    ):
        obj=directory/(stem+'.o')
        subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-g','-x','assembler-with-cpp','-c',
            str(ROOT/'src'/(stem+'.S')),'-o',str(obj)],cwd=ROOT/'default',check=True)
        p=raster_instructions(reference,target,obj,names,False)
        for name in names:compiled_section(obj,name,p[name])
        proofs.update(p)
        if stem=='mux_unique_stream':proofs['spy_mux_unique_prefill_read']=prefill_instructions(cold,video,obj)
    obj=directory/'unique_row.o'
    subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-g','-I../src','-x','assembler-with-cpp','-c',
        str(ROOT/'data/native/mux-unique/row.S'),'-o',str(obj)],cwd=ROOT/'default',check=True)
    p=raster_instructions(cold,video,obj,('spy_mux_unique_stream_row',),False)
    compiled_section(obj,'spy_mux_unique_stream_row',p['spy_mux_unique_stream_row']);proofs.update(p)
    # Reused row mechanics differ only in these explicit algorithm hooks.
    aliases={'spy_mux_unique_stream_row':'spy_mux_stream_row','spy_mux_unique_pointer':'SpiRamReadU16',
        'spy_mux_unique_target_length':'SpiRamReadU8','spy_mux_unique_overlaps':'spy_mux_stream_overlaps',
        'spy_mux_unique_init_core':'spy_mux_stream_init','spy_mux_unique_init_core_publish':'spy_mux_stream_init_publish',
        'spy_mux_unique_prefill_read':'SpiRamReadInto'}
    def mapped(path):
        s=symbols(path)
        for new,old in aliases.items():
            if new not in s and old in s:s[new]=s[old]
        return s
    with patch('summarize_queue_video.symbols',mapped):
        inherited_row=raster_instructions(prior,cold,obj,('spy_mux_unique_stream_row',),False)
        inherited_init=raster_instructions(prior,cold,directory/'mux_unique_init_core.o',('spy_mux_unique_init_core',),False)
    regions=(('mux_palette_bands',240),('spy_packed_palrow',16),('spy_packed_audio',24),
        ('mux_stream_pointer',2),('mux_reload_required',1),('mux_reload_due',1),('sync_pulse',1),('sync_flags',1),('render_lines_count',1))
    raster=raster_instructions(root/'mux-retained-video/mux-retained-video.elf',video,
        root/'mux-append-video/obj/video.o',('spy_mux_hsync','spy_mux_prefix','spy_mux_draw_line'),True,regions,'spy_video_mux')
    return dict(guard_and_append_instructions=proofs,inherited_stream_row_mechanics=inherited_row,
        inherited_stream_initializer_mechanics=inherited_init,inherited_raster_and_inline_audio_instructions=raster)


def main():
    root=ROOT/'data/tests';reports={};programs={}
    for name in ('mux-append-retained','mux-append-video'):
        r=json.loads((root/name/'report.json').read_text())
        assert r['passed'] and r['rom_sha256']==h(source_rom())
        assert all(h(ROOT/p)==v for p,v in r['sources'].items())
        assert all(h(p)==v for p,v in r.get('dependencies',{}).items())
        assert all(h(p)==v for p,v in r['bindings'].items())
        elf=root/name/(name+'.elf');assert h(elf)==r['fixture_elf_sha256']
        code,raw=binary(elf),elf.with_suffix('.uze').read_bytes()
        assert raw[0x199]==4 and len(code)==struct.unpack_from('<I',raw,8)[0]<=61440
        assert raw[512:512+len(code)]==code and zlib.crc32(code)==struct.unpack_from('<I',raw,334)[0]
        assert raw[512+len(code):0xf200]==b'\xff'*(0xf200-512-len(code))
        assert raw[0xf200:]==(ROOT/'data/SpyVsSpy.dat').read_bytes()
        assert struct.unpack_from('<I',raw,405)[0]==len(raw)-0xf200
        assert h(elf.with_suffix('.uze'))==h(root/name/'run/fixture.uze')==r['fixture_uze_sha256']
        reports[name],programs[name]=r,len(code)
    cold,video=reports.values()
    assert cold['source_cases']==24 and cold['cases']==len(cold['results'])==168
    assert cold['candidate_base']==0x28200 and cold['candidate_end']==0x2de7c
    assert any(r['mode']==0 and r['allocated_after']>r['allocated_before'] for r in cold['results'])
    assert any(r['mode']==1 for r in cold['results'])
    for row in cold['results']:
        p=ROOT/row['plan_file'];assert h(p)==row['plan_sha256'] and p.stat().st_size==23775
        if row['mode']==0:assert row['guarded'] and 0<=row['allocated_before']<=row['allocated_after']<=1536
    assert video['cases']==len(video['results'])==26 and video['native_fields']==50
    assert video['native_pixel_checks']==3072000 and video['cache_checkpoints']==1500 and video['emphasis_rejections']==1
    for row in video['results']:
        assert h(ROOT/row['source'])==row['source_sha256'] and h(ROOT/row['plan_file'])==row['plan_sha256']
        verify((ROOT/row['plan_file']).read_bytes(),(ROOT/row['source']).read_bytes())
        assert row['native_fields']==(0 if row['unsupported_emphasis'] else 2)
        if row['native_fields']:assert row['line_clocks']==1820 and row['field_clocks']==476840
    edited=next(r for r in video['results'] if r['name']=='captured-room-sprite-tile')
    assert edited['append_mode']==0 and edited['guard_protocol']==1 and edited['initial_foreground_bytes']>640
    dense=next(r for r in video['results'] if r['name']=='dense-original-chr-sprite-tile')
    assert dense['guard_protocol']==2 and dense['initial_foreground_bytes']==1524 and dense['new_foreground_bytes']==448
    edge_path=root/'mux-append-retained/edges-report.json';edges=json.loads(edge_path.read_text())
    assert edges['passed'] and edges['cases']==9 and edges['successful_commit_after_rejections']
    assert edges['parent_report_sha256']==h(root/'mux-append-retained/report.json')
    assert all(h(ROOT/p)==v for p,v in edges['sources'].items())
    assert edges['fixture_elf_sha256']==cold['fixture_elf_sha256'] and edges['fixture_uze_sha256']==cold['fixture_uze_sha256']
    proofs=instruction_bindings(root)
    previous=root/'mux-patch-retained-summary.json';preceding=json.loads(previous.read_text())
    assert preceding['passed'] and preceding['qualification_makefile_sha256']==h(ROOT/'default/Makefile.packed')
    binding=root/'stream-runtime/current-binding.json';current=json.loads(binding.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze')==current['uze_sha256']
    reused=[r for r in cold['results'] if r['mode']==0];rebuilt=[r for r in cold['results'] if r['mode']==1]
    result=dict(passed=True,scope=__doc__,tool_sha256=h(Path(__file__)),
        reports={name:h(root/name/'report.json') for name in reports},edges_report_sha256=h(edge_path),program_bytes=programs,
        preceding_summary_sha256=h(previous),qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),
        native_instruction_bindings=proofs,source_cases=24,native_updates=168,append_updates=len(reused),cold_fallbacks=len(rebuilt),
        append_update_clocks=[min(r['cycles'] for r in reused),max(r['cycles'] for r in reused)],
        native_video_cases=26,native_fields=50,native_pixel_checks=3072000,cache_checkpoints=1500,emphasis_rejections=1,
        admission_failures=9,candidate_base=0x28200,candidate_end=0x2de7c,candidate_bytes=23676,
        unique_row_metadata_end=0x2e1e2,native_shared_row_lifetime_streaming_implemented=True,
        tested_spi_banks=4,native_fg_append_implemented=True,cache_reclamation_implemented=False,
        new_row_deduplication_implemented=False,live_update_deadline_qualified=False,
        full_game_fit_qualified=False,source_audio_controls_qualified=False,gameplay_integrated=False,
        physical_board_qualified=False,uzenet_implemented=False,current_build_binding_sha256=h(binding),normal_uze_sha256=current['uze_sha256'])
    write_if_changed(root/'mux-append-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: FG appends/shared lifetime streaming, 168 updates and 50 native fields; reclamation/live timing/gameplay remain open')


if __name__=='__main__':main()
