"""Conservative component-size audit, not an integrated or linkable game build."""
import json,subprocess
from pathlib import Path
from generate_full_color_line import generate_all
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/full-color-256k/flash-audit'

def main():
    OUT.mkdir(parents=True,exist_ok=True)
    def avr(*args):return subprocess.check_output(['wsl','--exec',*args],cwd=ROOT,text=True)
    symbols={v[2]:int(v[0],16) for line in (ROOT/'default/Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    size=avr('avr-size','default/Gauntlet.elf').splitlines()[1].split()
    baseline=int(size[0])+int(size[1])
    generate_all(OUT/'compact-all.S',runtime=True)
    definitions={'FC_RUNTIME_ENTRY':1,'FC_FULL_HERO':1,'FC_LIVE_HERO':1,
        'FC_TIMED_ENTRY':'fc_frame_timed_line','FC_TAIL_PADDING':57,'FC_LAST_MAP':symbols['s240_last_map']&65535,
        'FC_LAST_ROW':symbols['s240_last_map']&65535,'FC_ENTRY_WAIT':1327,'FC_FLASH_COUNT':49,
        'FC_RAM_PATTERN_COUNT':36,'FC_BACKGROUND_GROUP_COUNT':36,'FC_BACKGROUND_ALIAS':'0x6900',
        'FC_PIECE_FIRST_SLOT':36,'FC_PIECE_SOURCE':'0x5a0','FC_PIECE_SLOTS':'0x5c8',
        'FC_HERO_REMAP':'0x6b00','FC_PAIR_DECODE':symbols['pair_decode'],'FC_PAIR_ENCODE':symbols['pair_encode'],
        'FC_STREAMED_JOBS':1,'FC_JOB_REMAP':'0x6500','FC_JOB_COUNT':36,'FC_HUD_FONT':'0x5000',
        'fc_xfine':symbols['s240_fine']&65535}
    flags=[f'-D{k}={v}' for k,v in definitions.items()]
    files=['timed-line','hud-line','hud-handoff','world-loop','frame-entry','color-tile-load',
        'window-load','window-allocate','background-load','tile-blend-mask','tile-jobs','tile-stream',
        'piece-blend-pairs','piece-project','piece-job','hero-source','hero-job','hud-build']
    sources=[ROOT/'experiments/full-color'/f'{name}.S' for name in files]+[OUT/'compact-all.S']
    components={}
    for source in sources:
        obj=OUT/(source.stem+'.o')
        # WSL paths are relative to the shared game workspace.
        avr('avr-gcc','-mmcu=atmega644','-c','-include','avr/io.h','-Iexperiments/full-color',*flags,source.relative_to(ROOT).as_posix(),'-o',obj.relative_to(ROOT).as_posix())
        values=avr('avr-size',obj.relative_to(ROOT).as_posix()).splitlines()[1].split()
        assert int(values[2])==0
        components[source.stem]=int(values[0])+int(values[1])
    data={'flash_terrain_bank':4096,'hero_pair_remap':256,'hero_palette_map':16,
        'scene_background_aliases':36,'scene_draw_commands':108,'complete_hud_font':376}
    code=sum(components.values());assets=sum(data.values());total=code+assets
    old=symbols['__vector_13']-symbols['s240_render']
    names=('HudGlyph','HudDraw','MonoTile','ComposeHeroRows','SpriteCell',
        'SpriteBackground','DescriptorWindow','Stamp','PlayerSpritesDraw')
    sized={v[3]:int(v[1],16) for line in avr('avr-nm','-S','default/Gauntlet.elf').splitlines()
        if len(v:=line.split())==4 and v[3] in names}
    # Allow independent alignment of terrain (512), two hero tables and font (256).
    padding=511+3*255
    result=dict(scope='Object component sizes and conditional replacement model; NOT an integrated link or flash-fit proof',
        baseline_flash=baseline,budget=61440,components=components,component_code_bytes=code,
        candidate_data=data,candidate_data_bytes=assets,candidate_total_without_padding=total,
        conservative_alignment_allowance=padding,
        add_without_removal=baseline+total,
        legacy_raster_span=dict(start=symbols['s240_render'],end=symbols['__vector_13'],bytes=old),
        replace_entire_legacy_span=dict(unpadded=baseline-old+total,with_alignment_allowance=baseline-old+total+padding),
        additional_port_candidates=sized,additional_candidate_bytes=sum(sized.values()),
        caveats=['Legacy raster span also supports frontend scenes; cannot remove it until those scenes are ported.',
            'No old foreground/compositor code is credited as removable; candidate font counts all 376 bytes.',
            'Scene tables are for one audited view, not all levels; final terrain bank selection and asset mappings remain open.',
            'Actual relocations, menu support, network integration, and new adapters still require an integrated link.'])
    (OUT/'result.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({k:v for k,v in result.items() if k not in ('components','caveats')},indent=2))
if __name__=='__main__':main()

