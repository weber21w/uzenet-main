"""Stage the same single-file adventure image for browser verification."""
import argparse,hashlib,json,shutil,struct
from pathlib import Path
from uze_bundle import indexed_archive
from make_support import adventure_files
from test_scanout import symbols

ROOT=Path(__file__).resolve().parents[1]

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--out',type=Path,default=ROOT/'default/releases/single-file-build18-20261116')
    parser.add_argument('--build',type=int,default=18)
    args=parser.parse_args();out=args.out
    out.mkdir(parents=True,exist_ok=True)
    source=ROOT/'default/combat/combat.uze'
    original=source.read_bytes()
    size=struct.unpack_from('<I',original,8)[0]
    assert original[:6]==b'UZEBOX' and len(original)==512+size and size<=61440
    files=adventure_files(source.parent)
    assert len(files)==58 and {'POWDER.DAT','I08.DAT','WORLD.DAT','NAV.DAT','D00.DAT','D09.DAT','MUSIC.DAT','GOVER.DAT','SPRITES.DAT','SIGNS.DAT','TERRAIN.DAT'}<=set(p.name for p in files)
    dependency,entries=indexed_archive(files)
    blob=(ROOT/'default/LINKAWAK.UZE').read_bytes()
    if blob[512:512+size]!=original[512:] or blob[61952:]!=dependency:
        raise ValueError('Run make PROFILE=combat before staging the browser release')
    target=out/'LINKAWAK.UZE';target.write_bytes(blob)
    shutil.copy2(ROOT/'tools/browser_sd_files.js',out/'sd-files.js')
    memory=json.loads((ROOT/'default/combat/memory.json').read_text())
    notes=('All runtime assets now stream from LINKAWAK.UZE. Keep that filename at the root of the SD card. Music continues during a UzeNet disconnect timeout. '
           'Tail Cave room 12 now closes its top and right shutters after Link clears the entry corridors, then reopens both after all four Keese are defeated. Original door artwork and collision update one object per field. The transient event resets on room re-entry and each trusted client resolves its own combat; remote swords can help defeat local enemies. Exploration leaves the doors open. The opening cue reuses the treasure sound; original door motion/sound and further dungeon events remain unfinished. '
           'The forest room 41 chest awards the Tail Key once, with original text and a saved/shared ownership flag. Push up against the Tail Cave keyhole with the key to unlock its gate; original open-door graphics and collision are applied over four fields. Normal dungeon entry, return and room re-entry preserve the unlocked gate. Both key and gate facts synchronize over cable/UzeNet, including late join. The original raccoon/maze sequence, owl cutscene, held-key animation and gate rumble remain unfinished; unlocking uses the existing treasure sound. '
           'Tail Cave includes all four authored Gels in rooms 05/13 and four hiding Zols in room 15. Existing native handlers provide clinging, emergence, hopping, combat and personal drops, with original source art and dungeon OBJ colors. Remaining dungeon enemies, small keys, equipment, puzzles and completion remain unfinished. '
           'Rare native low-health loot can produce restorative fairies, using the original fairy tile/facing flips and 34-frame pickup sound. They wander, approach distant Link and heal on body contact; swords and peers cannot collect them. Effects and the Cukeman/fairy atlas are relocated within existing 128 KiB SPI RAM. Hidden placed fairies and full original loot tables remain unfinished. Scratch capacity is 53 tiles, shared between C and assembly. Local sword swings collect nearby loose rupees and hearts, including revealed authored hearts; bounce delays and pickup limits remain. Remote sword assistance cannot collect personal rewards, and key-item rules are unchanged. '
           'Eight-bit controller and custom DMG mixer paths remain. Controls: Y confirms/attacks, B shields/cancels, Start+B casts powder. Start+Y toggles exploration; Start+Up cycles dungeon sets. Select+B hosts cable play, Select+Y joins, Select+B+Y disconnects. During gameplay hold Start then press Select for UzeNet offline or keyboard chat when linked. '
           f'Flash uses {memory["flash"]} bytes with {memory["flash_remaining"]} free; static SRAM is {memory["sram"]} bytes with {memory["sram_remaining_for_stack"]} left for stack. '
           'All 58 assets are appended. Both peers should update. Full game/story and dungeon progression remain unfinished. Hardware is untested.')
    manifest=dict(bundle_format='UZFILES2',room_rom_id='LADXCO01',build=args.build,controller_bits=8,controller_layout='nes' if '#define LA_PAD8_NES 1' in (ROOT/'default/combat/options.h').read_text() else 'snes-first8',title="Link's Awakening DX",
        version=f'Co-op prototype {args.build}',file_name=target.name,sha256=hashlib.sha256(blob).hexdigest(),
        file_size=len(blob),source_sha256=hashlib.sha256(original).hexdigest(),files=entries,
        description='Native Uzebox port prototype. Choose LOCAL, UZELINK or UZENET on the title. Connected opening areas, local combat and two-player trusted-client co-op with late joining. Full game/story completion is not implemented.',
        release_notes=notes)
    (out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    names=('screen','opening_phase','opening_room','world_room','interior','dialogue',
           'music_track','live_enabled','live_error','live_missed','music_underruns',
           'title_mode','link_role','exploration','save_error')
    linked=symbols('combat')
    (out/'symbols.json').write_text(json.dumps({name:linked[name] for name in names},indent=2)+'\n')
    print(json.dumps({k:v for k,v in manifest.items() if k!='files'},indent=2))

if __name__=='__main__':main()


