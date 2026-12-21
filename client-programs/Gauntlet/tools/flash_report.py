"""Measured firmware and packaged asset sizes; loose exports are build inputs."""
from pathlib import Path
import json,hashlib
from uze_assets import ASSETS,verify
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'default'

def main():
    memory=json.loads((OUT/'memory.json').read_text())
    levels=json.loads((OUT/'levels.json').read_text())
    image=(OUT/'GAUNT128.UZE').read_bytes()
    package=verify(image,OUT)
    assets={name:(OUT/name).stat().st_size for name in ASSETS}
    report=dict(flash_bytes=memory['flash'],application_flash_budget=memory['application_flash_budget'],
        flash_remaining=memory['flash_remaining'],static_sram_bytes=memory['sram'],
        stack_capacity_bytes=memory['sram_remaining_for_stack'],
        zero_initialized_raster_sram_bytes=3328,
        numbered_levels=levels['numbered_levels'],extra_demo_levels=levels['extra_demo_levels'],
        resident_level_pack_bytes=levels['pack_bytes'],spi_capacity_bytes=131072,
        packaged_assets=assets,packaged_asset_bytes=sum(assets.values()),
        uze_bytes=package['bytes'],uze_sha256=hashlib.sha256(image).hexdigest(),
        loose_level_export_bytes=levels['sd_bytes'],
        speech_sample_flash_bytes=0,speech_fifo_sram_bytes=36,
        runtime_regions={
            'speech':[99136,106836],
            'music_capacity':[108225,117745],
            'special_art_and_sfx':[117746,119883],
            'special_palette_maps':[119883,119895],
            'gui_sfx':[119895,119995],
            'snapshot_reserved':[120000,120160],
            'six_enemy_shots':[120160,120196],
            'hero_frames':[120256,126400],
            'hero_arrows':[126400,126912],
            'hero_palette_record':[126912,127000],
            'hero_pair_lut':[127000,127257],
            'alternate_monster_chr':[127258,129306],
            'pause_map_staging':[129306,129399],
            'hud_font_and_treasure_cue':[130690,131068]},
        region_note='Half-open addresses. This lists major regions, not every world-state byte or free hole. Menu and ending scenes reuse world storage.',
        coverage='See OBJECT_COVERAGE.md; static ending presentation, no full TAS or fresh two-player timing certification.')
    (OUT/'flash-budget.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:report[k] for k in ('flash_bytes','flash_remaining','static_sram_bytes','stack_capacity_bytes','uze_bytes')},indent=2))
if __name__=='__main__':main()
