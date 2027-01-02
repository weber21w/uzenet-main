"""Reproducible native AVR build, without Make's case-insensitive .S/.s rules."""
from pathlib import Path
import argparse
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT/'build/adpcm'
KERNEL = Path(os.environ.get('UZEBOX_KERNEL', 'C:/uzebox-master/kernel' if os.name == 'nt' else str(ROOT.parents[1]/'kernel')))
AVR = Path(os.environ.get('AVR_BIN', 'C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin' if os.name == 'nt' else '/usr/bin'))


def tool(name, *args):
    command = [str(AVR/name), *map(str, args)]
    p = subprocess.run(command, cwd=ROOT, text=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if p.stderr: print(p.stderr, file=sys.stderr, end='')
    if p.returncode: raise RuntimeError(f'{name} exited {p.returncode}')
    return p.stdout


def pack():
    # A cached manifest alone is insufficient after somebody removes outputs.
    manifest = ROOT/'build/audio/audio.json'
    if manifest.exists():
        cached = json.loads(manifest.read_text())
        outputs = [ROOT/'build/audio/sfx.ad2']
        outputs += [ROOT/f'build/audio/music{i:02}.ad4' for i in range(len(cached['music']))]
        if not all(p.exists() for p in outputs): manifest.unlink()
    subprocess.run([sys.executable, str(ROOT/'Tools/build_audio.py')], check=True, cwd=ROOT)
    args = ['--raw-maps-dir', '../Assets/RawMapsFull', '--expected-level-count', '60',
            '--gui-dir', '../Assets/PakSource', '--music-inc', '../DataHeaders/music-compressed.inc',
            '--sfx-header', '../DataHeaders/Data_Audio.h', '--boss-header', '../DataHeaders/Data_Boss.h',
            '--boss-slots', '7', '--enable-officer', '--enable-mutant', '--enable-registered-bosses',
            '--player-header', '../DataHeaders/Data_Guard.h', '--player-frame', '0',
            '--officer-header', '../DataHeaders/Data_Guard.h', '--officer-frame-array', 'Data_guardSprite_frames', '--officer-data-array', 'Data_guardSprite',
            '--mutant-header', '../DataHeaders/Data_SS.h', '--mutant-frame-array', 'Data_ssSprite_frames', '--mutant-data-array', 'Data_ssSprite',
            '--tile-header', '../Game/TileTypes.h', '--generated-header', '../DataHeaders/WolfPakGenerated.h',
            '--registered-enemy-frames-header', '../DataHeaders/Data_RegisteredEnemyFrames.h', '--out', 'WOLF3D.PAK']
    subprocess.run([sys.executable, str(ROOT/'Tools/make_wolfpak.py'), *args], cwd=ROOT/'default', check=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--assets-only', action='store_true')
    parser.add_argument('--skip-assets', action='store_true')
    parser.add_argument('--unbatched', action='store_true', help='Reference renderer for A/B checks')
    parser.add_argument('--reference-walls', action='store_true', help='Original packed wall rasterizer for A/B checks')
    parser.add_argument('--reference-math', action='store_true', help='C fixed-point transforms for assembly A/B checks')
    parser.add_argument('--reference-projection', action='store_true', help='C perspective division for assembly A/B checks')
    parser.add_argument('--reference-height', action='store_true', help='C wall/sprite height division for assembly A/B checks')
    parser.add_argument('--reference-visibility-bits', action='store_true', help='Original PVS offset and bit shifts for A/B checks')
    parser.add_argument('--reference-seen-cache', action='store_true', help='Read seen-wall bytes from SPI on every mark for A/B checks')
    parser.add_argument('--reference-spi-descriptors', action='store_true', help='Round-trip deferred wall descriptors through SPI for A/B checks')
    parser.add_argument('--reference-map-access', action='store_true', help='Full PVS fetch and original toroidal tile indexing for A/B checks')
    parser.add_argument('--reference-hud-font', action='store_true', help='Per-pixel HUD glyph drawing for page-blit A/B checks')
    parser.add_argument('--reference-wall-patterns', action='store_true', help='Rebuild wall stipple bytes per texel run for A/B checks')
    parser.add_argument('--inline-wall-strip', action='store_true', help='Allow LTO to inline the wall-strip kernel for A/B checks')
    parser.add_argument('--isolate-wall-strip', action='store_true', help='Keep the assembly wall setup wrapper out of line for A/B checks')
    parser.add_argument('--reference-wall-strip', action='store_true', help='C packed-wall loop for assembly A/B checks')
    parser.add_argument('--reference-world-cache', action='store_true', help='Always rebuild frame lists for cache A/B checks')
    parser.add_argument('--solid-video', action='store_true', help='Solid doubled scanlines for comparison')
    parser.add_argument('--profile', action='store_true', help='Include diagnostic SPI counters')
    args = parser.parse_args()
    OUT.mkdir(parents=True, exist_ok=True)
    if not args.skip_assets: pack()
    if args.assets_only: return
    definitions = dict(VM23_SCANLINE_HOOK=1, VIDEO_MODE=0, VIDEO_MODE_PATH=(ROOT/'Kernel/videoMode23').as_posix(), INTRO_LOGO=0,
        PLATFORM_UZEBOX=1, PLATFORM_UZEBOX_MODE23=1, PF_USE_LSEEK=1, PF_USE_DIR=1, SPIRAM_DETECT_SIZE=1,
        UART=2, UART_RX_BUFFER_SIZE=64, UART_TX_BUFFER_SIZE=16, TRUE_RANDOM_GEN=1, NO_EEPROM_FORMAT=1,
        SOUND_MIXER=3, CUSTOM_SOUND_MIXER=1, NO_CHANNELS=1, ENABLE_MIXER=0, INCLUDE_DEFAULT_WAVES=0,
        AUDIO_OUT_HSYNC_CYCLES=240, AUDIO_OUT_VSYNC_CYCLES=240, SCROLLING=0,
        WOLF3D_ADPCM=1, WOLF3D_ENABLE_BOSS=1, WOLF3D_ENABLE_OFFICER=1, WOLF3D_ENABLE_MUTANT=1,
        WOLF3D_ENABLE_REGISTERED_BOSSES=1, WOLF3D_BOSS_SLOT_COUNT=7, WOLF3D_REGISTERED_MAPSET=1,
        WOLF3D_EXPECTED_LEVEL_COUNT=60, WOLF3D_SPRITE_GRAY_STIPPLE=1, WOLF3D_WALL_GRAY_STIPPLE=1,
        WOLF3D_WALL_SIDE_STIPPLE=1, WOLF3D_FLIP_DIRECTIONAL_SPRITE_SIDES=1, WOLF3D_DAMAGE_DIRECTION_INDICATOR=1,
        WOLF3D_SPI_COLLISION_DEBUG_HALT=1, WOLF3D_SEEN_WALL_SPI=1, RENDER_QUEUE_CAPACITY=8,
        WOLF3D_MAX_PROJECTILES=4, WOLF3D_PROJECTILE_ROCKET_SPEED=16, WOLF3D_PROJECTILE_FLAME_SPEED=12,
        WOLF3D_PLAYER_PROJECTILE_MUZZLE_OFFSET=12, WOLF3D_ENABLE_PROJECTILES=1,
        WOLF3D_ENABLE_PLAYER_ADVANCED_WEAPONS=1, WOLF3D_START_CHEAT_ALL_WEAPONS=1,
        WITH_SERIAL_LINK=1, WITH_UZENET=1, SERIAL_INPUT_RING_SIZE=4, SERIAL_INPUT_DELAY_FRAMES=1,
        SERIAL_HANDSHAKE_TIMEOUT_FRAMES=240, WOLF_NETWORK_LOST_TIMEOUT_FRAMES=240)
    if args.reference_walls: definitions['WOLF3D_FAST_PACKED_WALL_SPANS'] = 0
    if args.reference_math: definitions['WOLF3D_REFERENCE_FIXED_MATH'] = 1
    if args.reference_projection: definitions['WOLF3D_REFERENCE_PROJECTION'] = 1
    if args.reference_height: definitions['WOLF3D_REFERENCE_HEIGHT'] = 1
    if args.reference_visibility_bits: definitions['WOLF3D_REFERENCE_VISIBILITY_BITS'] = 1
    if args.reference_seen_cache: definitions['WOLF3D_REFERENCE_SEEN_CACHE'] = 1
    if args.reference_spi_descriptors: definitions['WOLF3D_REFERENCE_SPI_DESCRIPTORS'] = 1
    if args.reference_map_access: definitions['WOLF3D_REFERENCE_MAP_ACCESS'] = 1
    if args.reference_hud_font: definitions['WOLF3D_REFERENCE_HUD_FONT'] = 1
    if args.reference_wall_patterns: definitions['WOLF3D_REFERENCE_WALL_PATTERNS'] = 1
    if args.inline_wall_strip: definitions['WOLF3D_REFERENCE_INLINE_STRIP'] = 1
    if args.isolate_wall_strip: definitions['WOLF3D_ISOLATE_WALL_STRIP'] = 1
    if args.reference_wall_strip: definitions['WOLF3D_REFERENCE_C_WALL_STRIP'] = 1
    if args.reference_world_cache: definitions['WOLF3D_REFERENCE_WORLD_CACHE'] = 1
    if args.solid_video: definitions['WOLF3D_FAST_SCANLINES'] = 0
    if args.profile: definitions['WOLF_SPI_PROFILE'] = 1
    if args.unbatched: definitions['WOLF3D_RENDER_BATCHING'] = 0
    flags = ['-mmcu=atmega644', '-Os', '-flto', '-finline-limit=2', '-fno-ipa-sra', '-mcall-prologues',
             '-fno-strict-aliasing', '-g', '-ffunction-sections', '-fdata-sections', '-fsigned-char',
             '-DF_CPU=28636360UL', '-Wall', '-Wextra', '-Wno-unused-parameter']
    metadata = json.loads((ROOT/'official-rom.json').read_text())
    definitions['WOLF_RELEASE_BUILD'] = metadata['build']
    flags += ['-D'+k+'='+str(v) for k,v in definitions.items()]
    flags += ['-I'+str(p) for p in (KERNEL, KERNEL/'videoMode23', KERNEL/'petitfatfs', ROOT/'Game', ROOT/'DataHeaders')]
    flags += ['-I'+str(ROOT.parents[1]/'custom-firmware/include')]
    flags += ['-I'+str(ROOT.parents[1]/'custom-firmware/client')]
    sources = [ROOT/'Kernel/uzeboxVideoEngineCore.s', KERNEL/'uzeboxCore.c', KERNEL/'uzeboxVideoEngine.c',
               KERNEL/'petitfatfs/pff.c', KERNEL/'petitfatfs/diskio.c', KERNEL/'spiram.s', ROOT/'Kernel/mixer/wolf_adpcm.s',
               ROOT/'Kernel/wolf_math.s', ROOT/'Kernel/wolf_wall.s']
    sources += [p for p in sorted((ROOT/'Game').glob('*.c'))]
    sources += [ROOT.parents[1]/'custom-firmware/client/un_minimal_avr.S']
    objects = []
    for source in sources:
        obj = OUT/(source.stem+'.o'); objects.append(obj)
        if source.suffix.lower() == '.s':
            assembly = tool('avr-gcc', *flags, '-x', 'assembler-with-cpp', '-E', source)
            # Relax C calls without changing cycle-counted assembly call widths.
            assembly = re.sub(r'(?m)^(\s*)(jmp|call)\s+([^;\n]+)', lambda m:m[1]+'.word '+('0x940c' if m[2]=='jmp' else '0x940e')+',pm('+m[3].strip()+')', assembly)
            safe = OUT/(source.stem+'-fixed.s'); safe.write_text(assembly)
            tool('avr-gcc', *flags, '-x', 'assembler', '-c', safe, '-o', obj)
        else:
            extra = ['-fshort-enums'] if source.parent == ROOT/'Game' else []
            tool('avr-gcc', *flags, *extra, '-std=gnu99', '-c', source, '-o', obj)
    elf = OUT/'Wolfenduino.elf'
    tool('avr-gcc', *flags[:7], '-Wl,--gc-sections,--relax', '-Wl,-Map='+str(OUT/'Wolfenduino.map'), *objects, '-o', elf)
    tool('avr-objcopy', '-O', 'binary', '-R', '.eeprom', elf, OUT/'Wolfenduino.bin')
    tool('avr-objcopy', '-O', 'ihex', '-R', '.eeprom', elf, OUT/'Wolfenduino.hex')
    (OUT/'Wolfenduino.lss').write_text(tool('avr-objdump', '-d', '-z', elf))
    symbols = tool('avr-nm', '-n', '-S', elf)
    (OUT/'Wolfenduino.sym').write_text(symbols)
    layout = OUT/'emulator_layout.s'
    tool('avr-gcc', *[f for f in flags if f not in ('-flto', '-g')], '-fshort-enums', '-S', ROOT/'Tools/emulator_layout.c', '-o', layout)
    names = ['engine_size','state','player','map','frame','menu','hp','direction','weapon','world','door_size','level','remote_player','view_rot_sin']
    values = list(map(int,re.findall(r'\.word\s+(\d+)',layout.read_text())))
    assert len(values)==len(names)
    (OUT/'emulator_layout.json').write_text(json.dumps(dict(zip(names,values)),indent=2)+'\n')
    for forbidden in ('ProcessMusic', 'TriggerCommon', 'TriggerFx', 'UserPatchStreamReadByte', 'songBuf', 'patchPointers', 'tracks'):
        assert not re.search(r'\b'+forbidden+r'(?:\.lto_priv\.\d+)?$', symbols, re.M), forbidden
    sizes = {k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+', tool('avr-size', '-A', elf), re.M)}
    flash = sizes.get('.text',0)+sizes.get('.data',0)
    sram = sum(sizes.get(s,0) for s in ('.data','.bss','.noinit'))
    record = dict(flash_bytes=flash, flash_free=61440-flash, sram_static=sram, stack_headroom=4096-sram)
    (OUT/'memory.json').write_text(json.dumps(record,indent=2)+'\n')
    print(json.dumps(record,indent=2))
    assert flash <= 61440, 'ROM exceeds the 60 KiB bootloader-safe application area'
    assert sram <= 3584, 'Less than 512 bytes left for stack'
    # UZE header follows PackRom's documented v1 format; checksum is CRC32 of payload.
    import zlib
    binary = (OUT/'Wolfenduino.bin').read_bytes()
    header = bytearray(512); header[:6]=b'UZEBOX'; header[6]=1; header[7]=0
    struct.pack_into('<I',header,8,len(binary)); struct.pack_into('<H',header,12,2026)
    title = b'Wolfenduino EX'; author = b'JHoward / LWeber'
    header[14:14+len(title)] = title; header[46:46+len(author)] = author
    icon_raw = (ROOT/'DataHeaders/icon.raw').read_bytes()
    stride = 4 if len(icon_raw) == 1024 else 3
    for i in range(256):
        r, g, b = icon_raw[i*stride], icon_raw[i*stride+1], icon_raw[i*stride+2]
        header[78+i] = ((r & 0xE0) >> 5) | ((g & 0xE0) >> 2) | (b & 0xC0)
    struct.pack_into('<I',header,334,zlib.crc32(binary))
    header[409] = 64  # 4 MiB SPI RAM, also consumed by CUzeBox's ROM hint.
    header[338] = 16 | 32  # SPI RAM and ESP8266 supported.
    header[403] = 32  # Enable the ESP route with CUzeBox's automatic ROM hints.
    assert len(header) == 512 and len(binary) == flash
    (ROOT/'default/Wolfenduino.uze').write_bytes(header+binary)
    assert b'UZROMID1WOLF3DFX'+struct.pack('<I',metadata['build']) in binary
    struct.pack_into('<I',header,405,65536-61952+(ROOT/'default/WOLF3D.PAK').stat().st_size)
    with (ROOT/'default/WOLFEX.UZE').open('wb') as output:
        output.write(header+binary)
        output.write(b'\xff'*(61952-512-len(binary)))
        output.write(bytes(65536-61952))
        with (ROOT/'default/WOLF3D.PAK').open('rb') as assets:
            shutil.copyfileobj(assets,output)
    for ext in ('elf','hex','map','sym','lss'):
        shutil.copy2(OUT/f'Wolfenduino.{ext}',ROOT/'default'/f'Wolfenduino.{ext}')


if __name__ == '__main__': main()
