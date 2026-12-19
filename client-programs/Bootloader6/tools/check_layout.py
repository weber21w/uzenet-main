#!/usr/bin/env python3
"""Check BL5 entry points in the linked image; addresses are byte addresses."""
import pathlib
import subprocess
import sys
import tempfile


def check(elf):
    sections = {}
    for line in subprocess.check_output(["avr-objdump", "-h", str(elf)], text=True).splitlines():
        fields = line.split()
        if len(fields) >= 4 and fields[0].isdigit() and fields[1] in (".text", ".tile", ".prog"):
            sections[fields[1]] = (int(fields[3], 16), int(fields[2], 16))
    # .tile/.prog get load flags at objcopy time, so the linker alone may
    # miss overlaps with them. Check before producing a usable image.
    last = 0xF000
    for name in (".text", ".tile", ".prog"):
        start, size = sections[name]
        if start < last or start + size > 0x10000:
            raise ValueError(f"{name} overlaps another flash section or exceeds flash")
        last = start + size
    symbols = {}
    for line in subprocess.check_output(["avr-nm", "-n", str(elf)], text=True).splitlines():
        fields = line.split()
        if len(fields) == 3:
            symbols[fields[2]] = int(fields[0], 16)
    with tempfile.TemporaryDirectory() as directory:
        binary = pathlib.Path(directory) / "boot.bin"
        subprocess.run(["avr-objcopy", "-O", "binary",
                        "--set-section-flags", ".tile=alloc,load",
                        "--set-section-flags", ".prog=alloc,load,code",
                        "-j", ".text", "-j", ".tile",
                        "-j", ".prog", str(elf), str(binary)], check=True)
        image = binary.read_bytes()
    if len(image) != 0x1000:
        raise ValueError(f"expected a 4096-byte boot image, got {len(image)}")
    if image[2:6] != bytes.fromhex("b0 07 10 ad"):
        raise ValueError("BL5 signature moved or changed")
    if int.from_bytes(image[6:8], "big") < 0x5006:
        raise ValueError("version would fail bootlib detection")
    if image[6:8] != bytes.fromhex('60 00'):
        raise ValueError('Uzenet version must be 0x6000 at 0xF006')
    entries = {
        0xF000: "Initialize", 0xF008: "SD_CRC7_Byte", 0xF00A: "SD_CRC16_Byte",
        0xF00C: "SD_Wait_FF", 0xF00E: "SD_Command", 0xF010: "SD_Release",
        0xF012: "SD_Init", 0xF014: "SD_Read_Sector", 0xF016: "SD_Read_Sector_Rt",
        0xF01C: "FAT_Init", 0xF01E: "FAT_Get_Sector", 0xF020: "FAT_Read_Sector",
        0xF024: "FAT_Next_Sector", 0xF026: "FAT_Reset_Sector",
        0xF028: "FAT_Select_Root", 0xF02A: "FAT_Select_Cluster",
        0xF02C: "FAT_Get_File_Cluster", 0xF030: "Bootld_Request",
        0xF034: "__vector_13",
    }
    for address, name in entries.items():
        offset = address - 0xF000
        instruction = int.from_bytes(image[offset:offset + 2], "little")
        displacement = instruction & 0xFFF
        if displacement & 0x800:
            displacement -= 0x1000
        target = (address + 2 + displacement * 2) & 0xFFFF
        if instruction & 0xF000 != 0xC000 or target != symbols[name]:
            raise ValueError(f"entry 0x{address:04X} does not jump to {name}")
    for address in (0xF018, 0xF01A, 0xF022, 0xF02E):
        offset = address - 0xF000
        if image[offset:offset + 2] != b"\x08\x95":
            raise ValueError(f"reserved entry 0x{address:04X} changed")
    for name, address in (("Prog_Sector", 0xFF90), ("Prog_Page", 0xFFAA)):
        if symbols[name] != address:
            raise ValueError(f"{name} moved from 0x{address:04X}")
    for name in ("pal_fg", "pal_bg"):
        if symbols[name] & 15:
            raise ValueError(f"{name} must be 16-byte aligned for nibble lookup")
    if symbols['pal_fg'] >> 8 != symbols['pal_bg'] >> 8:
        raise ValueError('foreground/background palettes must share one RAM page')
    if symbols['uart_rx_buf'] & 63:
        raise ValueError('UART ring must be 64-byte aligned for masked pointer increment')
    if symbols['tileset'] & 7:
        raise ValueError('tileset must be eight-byte aligned for row addressing')
    for name in ('res_sd_sector', 'res_flash_sector', 'res_file_list'):
        if symbols[name] & 255:
            raise ValueError(f'{name} must be page aligned for private buffer helpers')
    if symbols['res_flash_sector'] != symbols['res_sd_sector'] + 512 or symbols['res_file_list'] != symbols['res_flash_sector'] + 512:
        raise ValueError('header, flash and directory buffers must not overlap')
    if symbols['_end'] & 65535 > 0xD80:
        raise ValueError('less than 864 bytes remain below the reserved stack top')
    if symbols['res_sd_sector'] - 6 <= symbols['uart_rx_errors']:
        raise ValueError('SD write record scratch overlaps UART state')
    if 'RGCR_data_list' in symbols and symbols['RGCR_data_list'] >> 8 != (symbols['RGCR_data_end'] - 1) >> 8:
        raise ValueError('UI messages must share a flash page')
    if len({(symbols['tileset'] + (ord(c) - 32) * 8) >> 8 for c in 'E12'}) != 1:
        raise ValueError('fallback glyphs must share a RAM page')
    if 'status_rx' in symbols:
        start = symbols['status_rx']
        if not 0 < (start & 255) < (start & 255) + 10 < 256:
            raise ValueError('status RX pointer must remain in one RAM page and exclude zero')
    if symbols['progress_tile'] != symbols['tileset'] + 123 * 8:
        raise ValueError('progress glyph moved')
    print("BL5 layout OK: API table, signature, version, and flash entry points")


if __name__ == "__main__":
    try:
        check(pathlib.Path(sys.argv[1]))
    except (ValueError, KeyError) as error:
        sys.exit(f"BL5 layout FAILED: {error}")
