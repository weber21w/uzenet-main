#!/usr/bin/env python3
"""Verify linked Mode 13 tile-table addresses and sizes."""
from __future__ import annotations

import argparse
import re
import subprocess
import json
from pathlib import Path
from typing import Dict, Tuple

TILE_BYTES = 32
BACKGROUND_SYMBOLS = ("ulogo_tiles", "title_tiles", "game_tiles")
COUNT_MACROS = {
    "ulogo_tiles": "ULOGO_TILE_COUNT",
    "title_tiles": "TITLE_TILE_COUNT",
    "game_tiles": "GAME_TILE_COUNT",
    "sprite_tiles": "SPRITE_TILE_COUNT",
    "bonus_sprite_tiles": "BONUS_SPRITE_TILE_COUNT",
}


def macro(text: str, name: str) -> int:
    match = re.search(rf"#define\s+{re.escape(name)}\s+(\d+)u?", text)
    if not match:
        raise SystemExit(f"ERROR: graphics contract is missing {name}")
    return int(match.group(1))


def read_symbols(nm: str, image: Path) -> Dict[str, Tuple[int, int]]:
    result = subprocess.run(
        [nm, "-n", "-S", str(image)],
        check=True,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )
    symbols: Dict[str, Tuple[int, int]] = {}
    for line in result.stdout.splitlines():
        match = re.match(
            r"^\s*([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+\S\s+(\S+)\s*$", line
        )
        if match:
            symbols[match.group(3)] = (int(match.group(1), 16), int(match.group(2), 16))
    return symbols


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--elf", type=Path, required=True)
    parser.add_argument("--nm", default="avr-nm")
    parser.add_argument("--graphics-inc", type=Path, required=True)
    parser.add_argument("--arcade-game",action="store_true")
    parser.add_argument("--vram-tail-state",action="store_true")
    args = parser.parse_args()

    inc_text = args.graphics_inc.read_text(encoding="utf-8", errors="replace")
    expected = {
        symbol: macro(inc_text, count_macro) * TILE_BYTES
        for symbol, count_macro in COUNT_MACROS.items()
    }
    expected['sprite_frame_flags'] = 128
    backgrounds=BACKGROUND_SYMBOLS
    if args.arcade_game:
        for name in BACKGROUND_SYMBOLS:del expected[name]
        expected['arcade_game_tiles']=4096
        expected['bonus_sprite_tiles']+=9*32
        backgrounds=('arcade_game_tiles',)
        listing_names=subprocess.check_output([args.nm,'-n',str(args.elf)],text=True)
        if re.search(r'\barcade_title_tiles$',listing_names,re.MULTILINE):
            meta=json.loads((args.elf.resolve().parents[1]/'generated/game-assets.json').read_text())
            expected['arcade_title_tiles']=meta['title_bank_bytes']
            expected['sprite_tiles']=meta['sprite_tiles']*32
            backgrounds+=('arcade_title_tiles',)
        if re.search(r'\barcade_entrance_bot_tiles$',listing_names,re.MULTILINE):
            meta=json.loads((args.elf.resolve().parents[1]/'generated/game-assets.json').read_text())
            expected['arcade_entrance_bot_tiles']=meta['entrance_bot_bank_bytes']
            backgrounds+=('arcade_entrance_bot_tiles',)
        if re.search(r'\barcade_tutorial_tiles$',listing_names,re.MULTILINE):
            meta=json.loads((args.elf.resolve().parents[1]/'generated/game-assets.json').read_text())
            expected['arcade_tutorial_tiles']=meta['tutorial_tiles']*32
            expected['bonus_sprite_tiles']+=meta.get('popup_atlas_bytes',meta['tutorial_popup_bytes'])
            backgrounds+=('arcade_tutorial_tiles',)

    symbols = read_symbols(args.nm, args.elf)
    if args.arcade_game and 'arcade_tutorial_tiles' in symbols:
        for bank,tables in meta.get('bank_prefix_tables',{}).items():
            base=symbols[bank][0];occupied=set()
            for name,length in tables.items():
                if name not in symbols:
                    raise SystemExit(f'ERROR: missing packed ROM table {name}')
                address,size=symbols[name];cells=set(range(address,address+size))
                if size!=length or address<base-256 or address+size>base or cells&occupied:
                    raise SystemExit(f'ERROR: {name} does not fit exclusively inside the {bank} alignment prefix')
                occupied|=cells
    if args.arcade_game and 'arcade_tutorial_tiles' in symbols:
        for bank,tables in meta.get('bank_tail_tables',{}).items():
            base,size=symbols[bank];limit=base+size+(-(256+size))%512;occupied=set()
            for name,length in tables.items():
                if name not in symbols:
                    raise SystemExit(f'ERROR: missing bank tail table {name}')
                address,actual=symbols[name];cells=set(range(address,address+actual))
                if actual!=length or address<base+size or address+actual>limit or cells&occupied:
                    raise SystemExit(f'ERROR: {name} does not fit exclusively inside the {bank} alignment tail')
                occupied|=cells
    if args.arcade_game and any(name in symbols for name in BACKGROUND_SYMBOLS):
        raise SystemExit('ERROR: unused legacy background banks remain in the arcade game')
    if 'sprite_flags' in symbols:
        raise SystemExit('ERROR: expanded 572-byte actor flag table is still linked')
    if 'BlitSprite' in symbols:
        raise SystemExit('ERROR: unused stock 8-bit blitter is still linked')
    for table in ('PaletteStandardToExtendedTable','PaletteExtendedToStandardTable'):
        if table not in symbols or symbols[table][0] & 255:
            raise SystemExit(f'ERROR: {table} must be page aligned for the fast blitter')
    # The corrected renderer must be in the linked (non-scrolling) branch.
    # Source-only validation previously passed while the patch replaced the
    # inactive scrolling function with the same name.
    listing = subprocess.check_output([args.nm, '-n', str(args.elf)], text=True)
    addresses={name:int(address,16) for address,kind,name in
               (line.split() for line in listing.splitlines() if len(line.split())==3)}
    if 'ArcadeBlitTile' in addresses:
        if addresses['ram_tiles_restore']-addresses['sprites']!=4:
            raise SystemExit('ERROR: direct actor renderer must allocate exactly one4-byte blitter scratch descriptor')
        tile_count=(addresses['palette']-addresses['ram_tiles'])//32 if addresses['ram_tiles']<addresses['palette'] else (addresses['__uze_ram_end']-addresses['ram_tiles'])//32
        if addresses['sprites_tile_banks']-addresses['ram_tiles_restore']!=tile_count*3:
            raise SystemExit('ERROR: direct actor renderer restore record count does not match tile capacity')
        for name,length in (('arcade_game_state',54),):
            if symbols[name][1]!=length:
                raise SystemExit('ERROR: '+name+' must be separately allocated ordinary SRAM')
            if not addresses[name]>=addresses['__bss_start']:
                raise SystemExit('ERROR: '+name+' still overlaps drawable tiles')
    if addresses.get('ram_tiles')==0x800600:
        if not 1<=tile_count<=128 or addresses['__uze_ram_end']-addresses['ram_tiles']!=tile_count*32:
            raise SystemExit('ERROR: invalid packed tile-pool size')
        for name,offset in [('frequency_cache',226),('interval_remainder',235),('arcade_scene_count',239),('arcade_rock_rom',240),('arcade_text_rom',246)]:
            if addresses.get(name)!=addresses['palette']+offset:
                raise SystemExit('ERROR: invalid spare-palette alias '+name)
        if 'arcade_scene_spill' in addresses:
            if addresses['arcade_scene_restore']!=addresses['vram']+952 or symbols['arcade_scene_spill'][1]!=8:
                raise SystemExit('ERROR: split scene records must use56 hidden footer bytes and8 spill bytes')
            if not addresses['arcade_scene_spill']>=addresses['__bss_start']:
                raise SystemExit('ERROR: scene spill overlaps video storage')
        elif symbols['arcade_scene_restore'][1]!=64:
            raise SystemExit('ERROR: packed scene restore table must be64 bytes')
    if 'namco_build_offset' in addresses and addresses['namco_build_offset']==addresses.get('sprites'):
        # Lean-kernel aliases are deliberately narrow and have disjoint lifetimes.
        if tile_count!=63:
            raise SystemExit('ERROR: lean SRAM layout/count changed without a new stack audit')
        if any(name in addresses for name in ('font_tile_index','Screen','overlay_height','overlay_tile_bank','post_vsync_user_callback','fadeActive','joypad1_status_hi','joypad2_status_hi')):
            raise SystemExit('ERROR: unused stock kernel state remains in lean build')
        if addresses.get('arcade_world_frame')!=addresses['vram']+1022:
            raise SystemExit('ERROR: frame time must occupy the last two map-padding bytes')
        if addresses['tile_table_lo']!=addresses['sprites_tile_banks']:
            raise SystemExit('ERROR: static bank pointers must not allocate SRAM')
        if addresses['namco_queue_read']-addresses['namco_controls']!=4*13:
            raise SystemExit('ERROR: packed audio must retain four 13-byte packets')
        if any(name in addresses for name in ('SetSpritesTileTable','SetSpritesTileBank')):
            raise SystemExit('ERROR: mutable sprite-bank setters remain in static-bank build')
    if 'net_rx_ring' in addresses and (addresses['net_rx_ring'] & 0xff) > 240:
        raise SystemExit('ERROR: net_rx_ring crosses a 256-byte SRAM page boundary')
    if args.vram_tail_state:
        base=addresses['vram']
        if addresses.get('ram_tiles' if addresses.get('ram_tiles')==0x800600 else 'spritesOn')!=base+1024:
            raise SystemExit('ERROR: VRAM alignment tail is not15 bytes after the1008-cell map and sentinel')
        for name,offset,length in (('arcade_life',1009,4),('arcade_progress',1013,4),('arcade_fruit',1017,5)):
            if addresses.get(name)!=base+offset or offset+length>1024:
                raise SystemExit('ERROR: '+name+' is not exclusively inside reserved VRAM alignment padding')
    if args.arcade_game and 'arcade_title_tiles' in addresses:
        start=addresses['BlitSpriteExtended']
        prefix=subprocess.check_output(['avr-objdump','-d',str(args.elf),
                '--start-address='+str(start),'--stop-address='+str(start+64)],text=True)
        hose=[int(v,16) for v in re.findall(r'subi\s+r23,\s+0x([0-9a-fA-F]+)',prefix)]
        if hose!=[meta['sprite_source_indices'].index(166)]:
            raise SystemExit('ERROR: linked hose classifier does not match the remapped actor atlas; regenerate and rebuild turbo.o')
    ram58=addresses.get('ram_tiles')==0x800600
    if (addresses.get('__uze_ram_start')!=0x800100 or
        addresses.get('ram_tiles')!=(0x800600 if ram58 else 0x800100) or
        addresses.get('palette')!=(0x800100 if ram58 else 0x800800) or
        addresses.get('vram')!=(0x800200 if ram58 else 0x800900) or
        '__do_clear_video_ram' not in addresses):
        raise SystemExit('ERROR: private kernel video RAM placement/startup clear is missing')
    if not (addresses['__uze_ram_end']<=addresses['__data_start']<=
            addresses['__data_end']<=addresses['__bss_start']<=addresses['__bss_end']):
        raise SystemExit('ERROR: video RAM, initialized data and BSS overlap')
    if 'render_hud_line' in addresses:
        if addresses.get('arcade_hud_pointers')!=addresses['palette']+248 or addresses['arcade_hud_pointers']+64!=addresses['vram']+56:
            raise SystemExit('ERROR: fixed HUD pointers must occupy spare palette tail and obsolete native HUD rows only')
    sections=subprocess.check_output(['avr-objdump','-h',str(args.elf)],text=True)
    video_section=re.search(r'^\s*\d+\s+\.uze_ram\s+([^\n]+)\n([^\n]+)',sections,re.MULTILINE)
    if (not video_section or 'CONTENTS' in video_section[2] or 'LOAD' in video_section[2] or
        int(video_section[1].split()[0],16)!=addresses['__uze_ram_end']-addresses['__uze_ram_start']):
        raise SystemExit('ERROR: video RAM must be reserved without a flash initializer')
    if re.search(r'\bBlitSprite$',listing,re.MULTILINE):
        raise SystemExit('ERROR: unused stock 8-bit blitter is still linked')
    flash_end = re.search(r'^([0-9a-fA-F]+)\s+\S\s+__data_load_end$',listing,re.MULTILINE)
    if not flash_end or int(flash_end.group(1),16)>61440:
        raise SystemExit('ERROR: linked firmware exceeds the 61,440-byte application region below the Uzebox bootloader')
    for label in ('m13_ram_body', 'm13_rom_body', 'm13_next_rom_from_ram'):
        if not re.search(rf'\b{label}$', listing, re.MULTILINE):
            raise SystemExit(f'ERROR: linked image is missing corrected renderer label {label}')
    for name, expected_size in expected.items():
        if name not in symbols:
            raise SystemExit(f"ERROR: linked image is missing {name}")
        address, size = symbols[name]
        if size != expected_size:
            raise SystemExit(
                f"ERROR: {name} has size {size}, expected {expected_size} bytes"
            )
        if address >= 0x10000:
            raise SystemExit(f"ERROR: {name} linked outside 16-bit flash address space")
        if address + size > 0x10000:
            raise SystemExit(
                f"ERROR: {name} crosses the 16-bit flash-address boundary "
                f"(0x{address:04x}..0x{address + size - 1:04x})"
            )

    for name in backgrounds:
        address, _ = symbols[name]
        if (address & 0x1FF) != 0x100:
            raise SystemExit(
                f"ERROR: {name} linked at 0x{address:04x}; "
                "Mode 13 requires address & 0x1ff == 0x100"
            )

    print("Dig Dug Mode 13 linked-address verification: PASS")
    for name in expected:
        address, size = symbols[name]
        print(f"  {name}: 0x{address:04x}, {size} bytes")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
