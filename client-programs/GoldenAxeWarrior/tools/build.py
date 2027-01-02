"""Build the native gameplay section with locally extracted SMS assets."""
import argparse
import os
from pathlib import Path
import shutil
import struct
import subprocess
import zlib
import json
import re

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "default" / ".build"
PROGRAM_LIMIT=61440
MUSIC_FILE_OFFSET=512+PROGRAM_LIMIT
ATMEL = Path(r"C:\Program Files (x86)\Atmel\Studio\7.0\toolchain\avr8\avr8-gnu-toolchain\bin")

def tool(name):
    directory = os.environ.get("AVR_BIN")
    if directory:
        candidate = Path(directory) / (name + (".exe" if os.name == "nt" else ""))
        if not candidate.is_file():
            raise SystemExit(f"Tool missing: {candidate}")
        return str(candidate)
    return shutil.which(name) or str(ATMEL / (name + ".exe"))

def build(skip_extract=False):
    BUILD.mkdir(parents=True, exist_ok=True)
    import hashlib
    if not skip_extract:
        from extract_game import extract
        extract()
        from check_sea_coast_source import check as check_sea_coast
        check_sea_coast()
        from check_western_clearing_source import check as check_western_clearing
        check_western_clearing()
        from check_southern_routes_source import check as check_southern_routes
        check_southern_routes()
        from check_fly_source import check as check_fly
        check_fly()
        from check_loot_source import check as check_loot
        check_loot()
        from check_hitboxes_source import check as check_hitboxes
        check_hitboxes()
        from check_statue_source import check as check_statues
        check_statues()
        from check_forest_routes_source import check as check_forest_routes
        check_forest_routes()
        from check_outer_extensions_source import check as check_outer_extensions
        check_outer_extensions()
        from check_rocky_pass_source import check as check_rocky_pass
        check_rocky_pass()
        from check_northern_grove_source import check as check_northern_grove
        check_northern_grove()
        from check_mountain_routes_source import check as check_mountain_routes
        check_mountain_routes()
        from check_death_source import check as check_death
        check_death()
        from check_appearance_source import check as check_appearance
        check_appearance()
        # ROM-derived test music/SFX are generated locally, never source assets.
        from trace_audio import ROM_SHA256
        rom = (ROOT / 'assets/Golden Axe Warrior (1991)(Sega).bin').read_bytes()
        if hashlib.sha256(rom).hexdigest() != ROM_SHA256:
            raise SystemExit('Unsupported ROM revision')
        from compile_music import compile_bank
        compile_bank(rom)
        from extract_frontend import extract as extract_frontend
        extract_frontend()
        from compile_effects import compile_effects
        compile_effects(rom)
    compatibility=hashlib.sha256((BUILD/'game_assets.h').read_bytes()+(BUILD/'GAWAST.DAT').read_bytes()+
        b''.join((ROOT/name).read_bytes() for name in ['game/core.h','game/core.c','game/render.c','game/sprite_span.S','game/coop.h','game/coop.c','storage/assets.c','storage/music.h','storage/music.c','network/network.c'])).digest()
    (BUILD/'network_id.h').write_text('#define GAW_NETWORK_COMPAT '+str(int.from_bytes(compatibility[:4],'little'))+'UL\n',encoding='ascii')
    kernel = Path(os.environ.get("UZEBOX_ROOT", str(ROOT.parents[1]))) / "kernel"
    if not (kernel / "uzeboxCore.c").exists():
        kernel = Path.home() / "dev/uzebox-master/kernel"
    defines = """VIDEO_MODE=3 RESOLUTION_EXT=1 VRAM_TILES_H=32 SCREEN_TILES_V=24
        FIRST_RENDER_LINE=20 SCROLLING=0 INTRO_LOGO=0 CENTER_ADJUSTMENT=0
        RTLIST_ENABLE=0 RT_ALIGNED=0 RAM_TILES_COUNT=30 MAX_SPRITES=0
        SPRITES_AUTO_PROCESS=0 UART=0 NO_EEPROM_FORMAT=1 CONTROLLERS_VSYNC_READ=1
        SOUND_MIXER=MIXER_TYPE_CUSTOM CUSTOM_SOUND_MIXER=1 NO_CHANNELS=1
        ENABLE_MIXER=0 SOUND_CHANNEL_5_ENABLE=0 BUFFERED_AUDIO=0
        AUDIO_OUT_HSYNC_CYCLES=217 AUDIO_OUT_VSYNC_CYCLES=66""".split()
    flags = ["-mmcu=atmega644", "-DF_CPU=28636360UL", "-Os", "-std=gnu99",
             "-Wall", "-Wextra", "-fsigned-char", "-fno-common",
             "-flto", "-ffunction-sections", "-fdata-sections", f"-I{kernel}", f"-I{ROOT}"]
    flags += ["-D" + d for d in defines]
    (BUILD/'build_flags.json').write_text(json.dumps(flags))
    # Ask the AVR compiler for layout; host C alignment differs on Windows.
    layout={name:f'offsetof(Game,{name})' for name in
            ['room','health','tick','attack','steps','paused','random','enemy_state','projectiles',
             'room_changed','map_open','visited','can_split','enemies','direction','invincible',
             'dialog','save_requested','coins','defeated','keys','feather','oil','apple','menu','checkpoint','net_mode','peer_room','generation','shot_generation','quests','title','title_mode','has_save','start_requested','death_timer','mana','burned','fly','statues','statue_freeze']}
    layout.update(size='sizeof(Game)',projectile_life='offsetof(Projectile,life)',
                  projectile_size='sizeof(Projectile)',enemy_size='sizeof(Enemy)',
                  projectile_reflected='offsetof(Projectile,reflected)')
    layout.update({f'coop_{name}':f'offsetof(Coop,{name})' for name in ['owner','ready','have_state','count','received','session','head','pending']})
    layout['coop_size']='sizeof(Coop)'
    probe=BUILD/'game_layout.c'
    probe.write_text('#include <stddef.h>\n#include "game/coop.h"\n'+
                     '\n'.join(f'char layout_{k}[({v})+1];' for k,v in layout.items()),encoding='ascii')
    subprocess.run([tool('avr-gcc'),*[f for f in flags if f!='-flto'],'-S',str(probe),'-o',str(BUILD/'game_layout.s')],check=True)
    sizes={k:int(v)-1 for k,v in re.findall(r'\.size\s+layout_(\w+),\s*(\d+)',
                                           (BUILD/'game_layout.s').read_text())}
    assert sizes.keys()==layout.keys(),sizes
    (BUILD/'game_layout.json').write_text(json.dumps(sizes,indent=2)+'\n',encoding='ascii')
    sources = [kernel / "uzeboxVideoEngineCore.s", kernel / "uzeboxCore.c",
               kernel / "uzeboxVideoEngine.c", ROOT / "main.c",
               ROOT / "game/core.c", ROOT / "game/render.c", ROOT / "game/sprite_span.S", ROOT / "game/save.c", ROOT / "audio/game_audio.c",
               ROOT / "audio/sms_psg.c", ROOT / "audio/output.c", ROOT / "audio/sms_mixer.S", ROOT / "game/coop.c",
               ROOT / "network/network.c", ROOT / "network/un_minimal_avr.S",
               ROOT / "storage/music.c", ROOT / "storage/assets.c", kernel / "spiram.s"]
    objects = []
    for source in sources:
        obj = BUILD / (source.stem + ".o")
        extra = ["-x", "assembler-with-cpp", "-Wa,-mno-link-relax"] if source.suffix.lower() == ".s" else []
        subprocess.run([tool("avr-gcc"), *flags, *extra, "-c", str(source), "-o", str(obj)], check=True)
        objects.append(str(obj))
    elf = BUILD / "GoldenAxeWarrior.elf"
    subprocess.run([tool("avr-gcc"), "-mmcu=atmega644", "-flto", "-Os", "-mcall-prologues",
                    f"-Wl,-Map={BUILD / 'GoldenAxeWarrior.map'},--gc-sections,-T,{ROOT / 'flash_limit.ld'}",
                    *objects, "-o", str(elf)], check=True)
    syms=subprocess.check_output([tool('avr-nm'),'-n',str(elf)],text=True)
    (BUILD/'symbols.json').write_text(json.dumps({n:int(a,16)-0x800000 for a,n in
        re.findall(r'^([0-9a-f]+) [bBdD] ([\w.]+)$',syms,re.M)},indent=2))
    binary = BUILD / "GoldenAxeWarrior.bin"
    subprocess.run([tool("avr-objcopy"), "-O", "binary", "-R", ".eeprom", str(elf), str(binary)], check=True)
    program = binary.read_bytes()
    if len(program) > PROGRAM_LIMIT:
        raise SystemExit("Program exceeds resident-bootloader flash budget")
    header = bytearray(512)
    header[:6] = b"UZEBOX"
    header[6] = 1
    struct.pack_into("<IH", header, 8, len(program), 2026)
    title = b"Golden Axe Warrior Native"
    header[14:14+len(title)] = title
    header[46:46+len(b"Uzebox port")] = b"Uzebox port"
    if (ROOT / "icon.raw").exists():
        _ic = (ROOT / "icon.raw").read_bytes()
        header[78:334] = bytes(((_ic[i*3]&0xE0)>>5)|((_ic[i*3+1]&0xE0)>>2)|(_ic[i*3+2]&0xC0) for i in range(256))
    struct.pack_into("<I", header, 334, zlib.crc32(program))
    desc = b"Choose Solo or UzeNet; A attack/talk, B items"
    header[339:339+len(desc)] = desc
    output = ROOT / "default/GAW.UZE"
    # BL5 flashes only the declared program length. The sector-aligned SD
    # trailer follows the same padded 60 KiB layout as the Zelda3 bundle.
    music=(BUILD/'GAWMUS.DAT').read_bytes()
    output.write_bytes(header+program.ljust(PROGRAM_LIMIT,b'\xff')+music)
    shutil.copy2(output,BUILD/'gameplay.uze')
    subprocess.run([tool("avr-size"), "-C", "--mcu=atmega644", str(elf)], check=True)
    print(output)
    print(f'Bundle: {len(program)} flash bytes; music at byte {MUSIC_FILE_OFFSET}; {output.stat().st_size} SD bytes')
    from build_frontend import build as build_frontend
    build_frontend(flags)

if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--skip-extract", action="store_true")
    a = p.parse_args()
    build(skip_extract=a.skip_extract)
