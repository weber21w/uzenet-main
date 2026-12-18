#!/usr/bin/env python3
"""Bind the native Mode 13 candidate's tests, build and single-UZE package."""
import json
import struct
import zlib
from pathlib import Path
from hashlib import sha256
from rom import ROOT,write_if_changed


def digest(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main():
    names=['data/native/frame-ram13-build.json','data/tests/ram13-jobs/report.json','data/tests/frame-ram13-live/report.json','data/tests/frame-ram13-work/report.json']
    names+=['data/tests/ppu-bulk/report.json','data/tests/oam-publish-bulk/report.json','data/tests/graphics-frame-batch-ram13/report.json','data/tests/frame-ram13-profile/report.json','data/tests/ram13-spi-tick-optimized/report.json']
    build,tiles,live,work,ppu,oam,graphics,profile,spi=reports=[json.loads((ROOT/p).read_text()) for p in names]
    names.append('data/tests/oam-sequence/report.json')
    sequence=json.loads((ROOT/names[-1]).read_text());reports.append(sequence)
    names.append('data/tests/frame-ram13-update-5/report.json')
    moving=json.loads((ROOT/names[-1]).read_text());reports.append(moving)
    names.append('data/analysis/band-palettes.json')
    palettes=json.loads((ROOT/names[-1]).read_text());reports.append(palettes)
    names.append('data/tests/ram13-alpha/report.json')
    alpha=json.loads((ROOT/names[-1]).read_text());reports.append(alpha)
    names.append('data/tests/frame-cache/report.json')
    cache=json.loads((ROOT/names[-1]).read_text());reports.append(cache)
    names.append('data/tests/ram13-pairs/report.json')
    pairs=json.loads((ROOT/names[-1]).read_text());reports.append(pairs)
    names.append('data/tests/room-cache/report.json')
    room=json.loads((ROOT/names[-1]).read_text());reports.append(room)
    names.append('data/tests/ram13-spi-game-room-cache/report.json')
    game_spi=json.loads((ROOT/names[-1]).read_text());reports.append(game_spi)
    names.append('data/tests/frame-source-data/report.json')
    state_data=json.loads((ROOT/names[-1]).read_text());reports.append(state_data)
    names.append('data/tests/oam-pingpong/report.json')
    pingpong=json.loads((ROOT/names[-1]).read_text());reports.append(pingpong)
    names.append('data/tests/ppu-attributes-cache/report.json')
    attributes=json.loads((ROOT/names[-1]).read_text());reports.append(attributes)
    names.append('data/analysis/attack-tile-demand/report.json')
    attack=json.loads((ROOT/names[-1]).read_text());reports.append(attack)
    assert attack['native_replay'] and attack['fit_required']
    assert all(c['native']['status']==0 and c['native']['original_pixels_verified'] for c in attack['stress_cases'])
    assert build['passed_build'] and all(r['passed'] for r in reports[1:])
    for report in reports:
        for name,expected in report.get('sources',report.get('native_source_sha256',{})).items():
            path=Path(name);path=path if path.is_absolute() else ROOT/path
            assert digest(path)==expected,('stale evidence',path)
    # GAS .include files are not emitted in CPP dependency lists. Bind every
    # generated renderer output through the manifest already bound by build.
    assets_name='data/ram13/manifest.json'
    assets=json.loads((ROOT/assets_name).read_text());names.append(assets_name)
    assert tiles['chr_dictionary_rows']==2048
    for name,expected in assets['outputs'].items():
        assert digest(ROOT/'data/ram13'/name)==expected,('stale renderer asset',name)
    for name,expected in assets['sources'].items():
        assert digest(ROOT/name)==expected,('stale renderer conversion',name)
    assert spi['elf_sha256']==build['elf_sha256'] and spi['tool_sha256']==digest(ROOT/'tools/profile_frame_spi.py')
    assert game_spi['elf_sha256']==build['elf_sha256'] and game_spi['tool_sha256']==digest(ROOT/'tools/profile_frame_spi.py')
    for record in build['objects']:
        for name,expected in record['dependencies'].items():assert digest(name)==expected,('stale object input',name)
    elf=ROOT/'default/SpyRam13.elf';uze=elf.with_suffix('.uze')
    assert digest(elf)==build['elf_sha256'] and digest(uze)==build['uze_sha256']
    data=uze.read_bytes();payload=(ROOT/'data/SpyVsSpy.dat').read_bytes();size=build['program_bytes']
    assert data[:6]==b'UZEBOX' and len(data)==512+61440+len(payload)
    assert data[0xf200:]==payload and set(data[512+size:0xf200])<={255}
    assert struct.unpack_from('<I',data,0x14e)[0]==zlib.crc32(data[512:512+size])
    intervals=live['publication_milliseconds'];valid=[r for r in tiles['results'] if 'pixels' in r]
    summary=dict(passed=True,scope='Cooperative Mode 13 candidate; logic and rendering deadlines are qualified separately for the measured session only.',
        sources={p:digest(ROOT/p) for p in names},uze_sha256=digest(uze),width=224,height=196,active_lines=192,
        source_x=[16,240],source_y_bands=[[16,112],[120,216]],pixel_scale=[1,1],black_padding_lines=4,
        program_bytes=size,program_headroom=61440-size,single_uze_bytes=len(data),external_spi_ram_bytes=131072,
        native_sprite_first=True,spi_sprite_pixel_staging=False,component_cases=len(valid),
        component_pixels=sum(r['pixels']*2 for r in valid),component_beam_qualified=tiles['beam_checked'],
        live_publications=len(live['frames']),native_work_passes=len(work['passes']),
        original_nmi_frame_yields=work['original_nmi_frame_yields'],work_apu_status_input=work['apu_status_input'],
        native_data_address_checks=state_data['ram_mirror_reads']+state_data['rom_reads_and_ignored_writes']+state_data['unsupported_io_reads_and_writes'],
        ppu_transfer_cases=ppu['cases'],oam_publication_cases=oam['cases'],metasprite_submission_cases=graphics['cases'],
        consecutive_oam_publication_cases=sequence['cases'],
        alternating_oam_publication_cases=pingpong['cases'],
        attribute_cache_cases=attributes['cases'],cooperative_render_jobs=True,
        hud_geometry_cases=tiles['hud_geometry_cases'],
        chr_dictionary_rows=tiles['chr_dictionary_rows'],resident_sprite_chr_bytes=assets['sprite_chr']['resident_bytes'],
        attack_capacity_stress_cases=attack['stress_cases'],
        clock_invalidation_cases=attributes['clock_dirty_cases'],
        incremental_clock_component_cases=sum(r.get('incremental_clock_update',False) for r in valid),
        incremental_clock_live_jobs=sum(r.get('background_update')==2 for r in live['render_snapshots']),
        full_background_live_jobs=sum(r.get('background_update')==1 for r in live['render_snapshots']),
        original_rom_clock_patterns=10,incremental_clock_ram_allocations=0,
        background_mask_bytes=len((ROOT/'data/ram13/rom-masks.bin').read_bytes()),
        resident_background_mask_bytes=sum(len((ROOT/'data/ram13'/n).read_bytes()) for n in ('mask-index.bin','mask-values.bin')),
        picture_inputs_frozen_until_publication=True,
        requested_logic_hz=60,requested_render_fps=30,
        logic_60hz_qualified=live['logic_60hz_qualified'],render_30fps_qualified=live['render_30fps_qualified'],
        requested_schedule_qualified=live['requested_schedule_qualified'],
        missed_logic_slots=live['missed_logic_slots'],catchup_logic_intervals=live['catchup_logic_intervals'],
        render_cadence_misses=live['render_cadence_misses'],
        metasprite_batch_bytes=graphics['ram13_batch_bytes'],
        retained_game_cache_preserved=all(r.get('game_cache_preserved') for r in valid),
        resident_page7_preserved=all(r.get('resident_page7_preserved') for r in valid),
        resident_page4_component_cases=sum(r.get('resident_page4_upper_preserved',False) for r in valid),
        presentation_cache_round_trips=cache['presentation_cases'],
        presentation_cache_transfer_sizes=sorted(set(r['bytes_each_way'] for r in cache['rows'])),
        room_index_cache_cases=room['reads'],
        room_index_repeated_physical_reads=room['physical_spi_reads_for_repeated_reads'],
        game_room_index_physical_reads=sum(r['function']=='SpiRamReadU8' and r['address']==0x1057e for r in game_spi['records']),
        publication_fields=[f['fields_since_publication'] for f in live['frames'][1:]],
        native_game_clocks=[r['active_excluding_raster_and_platform'] for r in profile['records']],
        moving_sprite_composition_clocks=moving['objects']['src/ram13_sprites.S'],
        maximum_rom_hud_tiles=max(r['rom_hud_tiles'] for r in valid),
        rom_hud_component_cases=sum(r['rom_hud_tiles']>0 for r in valid),
        unsafe_band_palette_rejections=sum(r.get('unsafe_palette_rejected',False) for r in tiles['results']),
        source_peak=next(r for r in valid if r['name']=='real-source-peak-7877'),
        prepared_frame_cases=sum('prepared_palette_reused' in r for r in valid),
        preparation_preserved_old_picture_cases=sum(r.get('old_picture_preserved_during_preparation',False) for r in valid),
        palette_audit_room_views=palettes['room_views'],
        maximum_room_background_colors=palettes['max_background_colors'],
        maximum_captured_band_colors=palettes['maximum_captured_displayed_colors'],
        partial_sprite_blend_cases=alpha['cases'],
        native_palette_conversion_cases=pairs['cases'],
        resident_prebuilt_palette_codebooks=pairs['resident_prebuilt_codebooks'],
        exhaustive_x_renderer_cases=sum(r['name'].startswith('all-x-') for r in valid),
        nine_color_viewport_pixels_checked=any(r['name']=='nine-colors-one-viewport' for r in valid),
        moving_render_window_spi_reads=moving['important_hits']['SpiRamReadInto'],
        moving_render_window_spi_writes=moving['important_hits']['SpiRamWriteFrom'],
        nmi_attribute_source_bursts=spi['counts'].get('SpiRamReadInto:state-0x1',0),
        nmi_attribute_ppu_bursts=spi['counts'].get('SpiRamReadInto:PPU',0),
        sprite_blit_example_clocks=next(r['blit_clocks'] for r in valid if r['name']=='captured-after-a'),
        continuous_publication_qualified=live['continuous_publication_qualified'],stack_guard_bytes=live['stack_guard'],
        publication_milliseconds=intervals,full_speed_qualified=live['full_speed_qualified'],tas_qualified=False,
        waveform_audio_qualified=False,uzenet_rollback_qualified=False)
    write_if_changed(ROOT/'data/tests/ram13-summary.json',json.dumps(summary,indent=2)+'\n')
    print(json.dumps(summary,indent=2))

if __name__=='__main__':main()
