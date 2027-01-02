#!/usr/bin/env python3
"""Build the self-contained SPI backend without installing a shared video mode."""
from pathlib import Path
import argparse
import hashlib
import json
import os
import shutil
import struct
import subprocess
import sys
import zlib

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "default/spi"
KERNEL = Path(os.environ.get("UZEBOX_ROOT", str(ROOT.parents[1]))) / "kernel"
if not (KERNEL / "uzeboxCore.c").exists():
    KERNEL = Path.home() / "dev/uzebox-master/kernel"


def toolchain(directory=None):
    if directory:
        return Path(directory)
    found = shutil.which("avr-gcc")
    if found:
        return Path(found).parent
    candidates = [Path("C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin")]
    for candidate in candidates:
        if (candidate / "avr-gcc.exe").exists():
            return candidate
    raise SystemExit("AVR GCC not found; use --avr-bin PATH")


def build(directory=None):
    OUT.mkdir(parents=True, exist_ok=True)
    metadata=json.loads((ROOT/'official-rom.json').read_text())
    assert metadata['room_rom_id']=='MOLENET1' and 1<=metadata['build']<=0xffffffff
    subprocess.run([sys.executable, str(ROOT / "tools/build_spi_assets.py")], check=True, cwd=ROOT)
    subprocess.run([sys.executable, str(ROOT / "tools/build_vs_audio.py")], check=True, cwd=ROOT)
    subprocess.run([sys.executable, str(ROOT / "tools/vs_compat.py")], check=True, cwd=ROOT)
    tools = toolchain(directory)
    executable = lambda name: str(tools / ("avr-"+name+(".exe" if os.name=="nt" else "")))
    flags = ["-mmcu=atmega644", "-Os", "-g", "-Wall", "-std=gnu99", "-DF_CPU=28636360UL",
             "-mcall-prologues", "-fno-inline-small-functions", "-fsigned-char", "-ffunction-sections", "-fdata-sections", "-flto",
             "-I"+KERNEL.as_posix(), "-I"+(ROOT / "spi_video/mode").as_posix(),
             "-DVIDEO_MODE=0", "-DVIDEO_MODE_PATH="+(ROOT / "spi_video/mode").as_posix(),
             "-DINTRO_LOGO=0", "-DSCREEN_TILES_V=18", "-DVRAM_TILES_H=20", "-DVRAM_TILES_V=18",
             "-DSCROLLING=0", "-DRAM_TILES_COUNT=1", "-DMAX_SPRITES=0",
             "-DSPRITES_AUTO_PROCESS=0", "-DSPRITES_VSYNC_PROCESS=0", "-DRTLIST_ENABLE=0",
             "-DVM14_SPI_SCANOUT=1", "-DVM14_RUNTIME_PALETTE=0", "-DVM14_BPP=2",
             "-DVM14_COLOR0=0", "-DVM14_COLOR1=255", "-DVM14_COLOR2=255", "-DVM14_COLOR3=255",
             "-DSOUND_MIXER=1", "-DMUSIC_ENGINE=STREAM", "-DSTREAM_MUSIC_RAM=0",
             "-DPF_USE_LSEEK=1", "-DMOLE_SPI_VIDEO=1", "-DMOLE_UZENET=1",
             "-DUART=2", "-DUART_RX_BUFFER_SIZE=64", "-DUART_TX_BUFFER_SIZE=8", "-DUN_MINIMAL_STREAM_EXTENSIONS=1", "-I"+(ROOT/"net").as_posix()]
    sources = [KERNEL / name for name in ("uzeboxVideoEngineCore.s", "uzeboxCore.c", "uzeboxVideoEngine.c",
               "uzeboxSoundEngineCore.s", "uzeboxSoundEngine.c", "spiram.s", "petitfatfs/pff.c", "petitfatfs/diskio.c")]
    flags.append('-DMOLE_ROM_BUILD='+str(metadata['build']))
    sources += [ROOT / name for name in ("spi_video/mole_video.c", "spi_video/error_screen.c", "spi_video/compositor.s", "vs_game.c", "vs_view.c", "vs_audio.c", "net/mole_network.c", "net/mole_uart.c", "net/un_minimal_avr.S", "MoleMania.c")]
    objects = []
    for source in sources:
        obj = OUT / (source.stem+".o")
        command = [executable("gcc")]+flags
        if source.suffix.lower()==".s":
            command += ["-x", "assembler-with-cpp"]
        command += ["-MMD", "-MF", str(obj.with_suffix(".d")), "-c", str(source), "-o", str(obj)]
        subprocess.run(command, check=True, cwd=OUT)
        objects.append(obj)
    elf = OUT / "MoleMania.elf"
    subprocess.run([executable("gcc"), "-mmcu=atmega644", "-flto", "-Wl,--gc-sections",
                    "-Wl,-Map="+str(OUT / "MoleMania.map")]+[str(p) for p in objects]+["-o", str(elf)], check=True, cwd=OUT)
    for kind, args in (("bin", ["-O", "binary"]), ("hex", ["-O", "ihex"])):
        subprocess.run([executable("objcopy")]+args+["-R", ".eeprom", str(elf), str(elf.with_suffix("."+kind))], check=True)
    symbols = subprocess.check_output([executable("nm"), "-n", str(elf)], text=True)
    elf.with_suffix(".sym").write_text(symbols)
    elf.with_suffix(".lss").write_text(subprocess.check_output([executable("objdump"), "-h", "-d", "-z", str(elf)], text=True))
    sizes = subprocess.check_output([executable("size"), "-A", str(elf)], text=True)
    import re
    sections = {name:int(size) for name,size in re.findall(r"^(\.\w+)\s+(\d+)\s+", sizes, re.M)}
    sram = sum(sections.get(name,0) for name in (".data", ".bss", ".noinit"))
    program = elf.with_suffix(".bin").read_bytes()
    if len(program)>61440 or sram>3900:
        raise SystemExit(f"Memory budget exceeded: {len(program)} flash, {sram} SRAM")
    header = bytearray(512)
    header[:8] = b"UZEBOX\1\0"
    struct.pack_into("<IH", header, 8, len(program), 2026)
    header[14:14+16] = b"Mole Mania SPI  "
    author = b"LEE WEBER (D3THADD3R)"
    header[46:46+len(author)] = author
    if (ROOT / 'icon.raw').exists():
        _ic = (ROOT / 'icon.raw').read_bytes()
        header[78:334] = bytes(((_ic[i*3]&0xE0)>>5)|((_ic[i*3+1]&0xE0)>>2)|(_ic[i*3+2]&0xC0) for i in range(256))
    struct.pack_into("<I", header, 334, zlib.crc32(program))
    header[338] = 16 | 32 # SPI RAM and optional ESP8266/UzeNet support
    header[409] = 2
    description = b"Quest + UzeNet VS; 128 KiB SPI RAM; bundled MOLE.DAT"
    header[339:339+len(description)] = description
    assets = (OUT / "MOLE.DAT").read_bytes()
    dependency = b"UZFILES1"+struct.pack("<HH",1,0)+b"MOLE.DAT\0\0\0\0"+struct.pack("<I",len(assets))+assets
    struct.pack_into("<I",header,405,len(dependency))
    package = bytes(header)+program+bytes([255])*(61440-len(program))+dependency
    marker=b'UZROMID1'+metadata['room_rom_id'].encode('ascii')+struct.pack('<I',metadata['build'])
    assert program.count(b'UZROMID1')==1 and marker in program, 'Missing or conflicting release identity'
    package_path = OUT / "MOLEMANI.UZE"
    package_path.write_bytes(package)
    subprocess.run([sys.executable, str(ROOT / "tools/validate_uze.py"), str(elf.with_suffix(".hex")), str(package_path)], check=True)
    assert package[61952:61960] == b"UZFILES1" and package[61980:] == assets
    report = dict(backend="SPI 160x144", flash=len(program), flash_free=61440-len(program),
                  sram=sram, stack_reserve=4096-sram, assets=len(assets), package_bytes=len(package),
                  sha256=hashlib.sha256(package).hexdigest())
    (OUT / "memory.json").write_text(json.dumps(report, indent=2)+"\n")
    for filename in ("MOLEMANI.UZE", "MoleMania.uze"):
        shutil.copy2(package_path, ROOT / "default" / filename)
    print(json.dumps(report, indent=2))


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--avr-bin")
    build(parser.parse_args().avr_bin)


