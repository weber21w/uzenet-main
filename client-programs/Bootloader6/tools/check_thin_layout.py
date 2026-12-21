#!/usr/bin/env python3
"""Verify BootLib ABI, 4 KiB flash layout, alignment, and SRAM bounds for BL6 Thin-Client."""
import pathlib
import subprocess
import sys
import tempfile


def check(elf: pathlib.Path):
    sections = {}
    for line in subprocess.check_output(["avr-objdump", "-h", str(elf)], text=True).splitlines():
        fields = line.split()
        if len(fields) >= 4 and fields[0].isdigit() and fields[1] in (".text", ".tail", ".prog", ".bss"):
            sections[fields[1]] = (int(fields[3], 16), int(fields[2], 16))

    for req in (".text", ".prog"):
        if req not in sections:
            raise ValueError(f"missing required flash section {req}")

    # Verify non-overlapping flash sections strictly inside 0xF000..0xFFFF.
    last = 0xF000
    flash_order = [name for name in (".text", ".tail", ".prog") if name in sections]
    for name in flash_order:
        start, size = sections[name]
        if start < last or start + size > 0x10000:
            raise ValueError(
                f"{name} (0x{start:04X}..0x{start + size:04X}) overlaps previous end 0x{last:04X} or exceeds 0x10000"
            )
        last = start + size

    symbols = {}
    for line in subprocess.check_output(["avr-nm", "-n", str(elf)], text=True).splitlines():
        fields = line.split()
        if len(fields) == 3:
            symbols[fields[2]] = int(fields[0], 16)

    with tempfile.TemporaryDirectory() as directory:
        binary = pathlib.Path(directory) / "boot.bin"
        objcopy_cmd = [
            "avr-objcopy", "-O", "binary",
            "--set-section-flags", ".prog=alloc,load,code",
            "-j", ".text", "-j", ".prog",
        ]
        if ".tail" in sections:
            objcopy_cmd.extend(["--set-section-flags", ".tail=alloc,load", "-j", ".tail"])
        objcopy_cmd.extend([str(elf), str(binary)])
        subprocess.run(objcopy_cmd, check=True)
        image = binary.read_bytes()

    if len(image) != 0x1000:
        raise ValueError(f"expected 4096-byte boot image, got {len(image)}")
    if image[2:6] != bytes.fromhex("b0 07 10 ad"):
        raise ValueError("BL5/BL6 signature 0xB007 0x10AD moved or changed")
    if image[6:8] != bytes.fromhex("60 00"):
        raise ValueError("UzeNet version must be 0x6000 at 0xF006")

    entries = {
        0xF000: "Initialize",
        0xF008: "SD_CRC7_Byte",
        0xF00A: "SD_CRC16_Byte",
        0xF00C: "SD_Wait_FF",
        0xF00E: "SD_Command",
        0xF010: "SD_Release",
        0xF012: "SD_Init",
        0xF014: "SD_Read_Sector",
        0xF016: "SD_Read_Sector_Rt",
        0xF01C: "FAT_Init",
        0xF01E: "FAT_Get_Sector",
        0xF020: "FAT_Read_Sector",
        0xF024: "FAT_Next_Sector",
        0xF026: "FAT_Reset_Sector",
        0xF028: "FAT_Select_Root",
        0xF02A: "FAT_Select_Cluster",
        0xF02C: "FAT_Get_File_Cluster",
        0xF030: "Bootld_Request",
        0xF034: "__vector_13",
    }
    for address, name in entries.items():
        offset = address - 0xF000
        instruction = int.from_bytes(image[offset:offset + 2], "little")
        displacement = instruction & 0xFFF
        if displacement & 0x800:
            displacement -= 0x1000
        target = (address + 2 + displacement * 2) & 0xFFFF
        if (instruction & 0xF000) != 0xC000 or target != symbols[name]:
            raise ValueError(f"entry 0x{address:04X} does not jump to {name}")

    for address in (0xF018, 0xF01A, 0xF022, 0xF02E):
        offset = address - 0xF000
        if image[offset:offset + 2] != b"\x08\x95":
            raise ValueError(f"reserved entry 0x{address:04X} changed")

    for name, address in (("Prog_Sector", 0xFF90), ("Prog_Page", 0xFFAA)):
        if symbols[name] != address:
            raise ValueError(f"{name} moved from 0x{address:04X} to 0x{symbols[name]:04X}")

    # Verify exact thin-client 38x24 RAM-font SRAM contract.
    ram_expected = {
        "ram_font": 0x0100,
        "vram": 0x0500,
        "linecol": 0x0890,
        "pal_fg": 0x0950,
        "pal_bg": 0x0960,
        "ui_ctrl": 0x0970,
        "icon_buf": 0x0A00,
        "cur_buf": 0x0B00,
        "audio_buf": 0x0C00,
        "res_sd_sector": 0x0E00,
        "res_sd_struct": 0x10E9,
    }
    for name, expected in ram_expected.items():
        actual = symbols[name] & 0xFFFF
        if actual != expected:
            raise ValueError(f"{name} at 0x{actual:04X}, expected 0x{expected:04X}")

    if symbols["ram_font"] & 255:
        raise ValueError("ram_font[1024] must be 256-byte page aligned")
    if (symbols["cur_buf"] >> 8) != ((symbols["cur_buf"] + 179) >> 8):
        raise ValueError("cur_buf[180] must reside within a single 256-byte SRAM page")
    if (symbols["str_probe_rx"] >> 8) != ((symbols["str_probe_rx"] + 3) >> 8):
        raise ValueError("str_probe_rx must reside within a single 256-byte Flash page")

    if (symbols["pal_fg"] & 15) or (symbols["pal_bg"] & 15):
        raise ValueError("pal_fg and pal_bg must be 16-byte aligned")
    if (symbols["pal_fg"] >> 8) != (symbols["pal_bg"] >> 8):
        raise ValueError("pal_fg and pal_bg must share one RAM page")
    if symbols["audio_buf"] & 255:
        raise ValueError("audio_buf must be 256-byte page aligned")
    if symbols["res_sd_sector"] & 255:
        raise ValueError("res_sd_sector must be 256-byte page aligned")
    bss_end = symbols["_end"] & 0xFFFF
    if bss_end != 0x1000:
        raise ValueError(f"unexpected .bss end 0x{bss_end:04X}, expected 0x1000")

    # Verify SPI RAM and HSYNC UART ring are completely absent.
    for forbidden in ("SpiRam_Probe", "SpiRam_Start", "uart_rx_buf", "Uart_Service"):
        if forbidden in symbols:
            raise ValueError(f"forbidden legacy symbol {forbidden} linked into thin-client image")

    text_start, text_size = sections[".text"]
    tail_start, tail_size = sections.get(".tail", (0xFF80, 0))
    prog_start, prog_size = sections[".prog"]
    gap_pre_tail = tail_start - (text_start + text_size)
    total_used = text_size + tail_size + prog_size
    print(
        f"BL6 Thin-Client layout OK: .text={text_size}B (free before .tail={gap_pre_tail}B), "
        f".tail={tail_size}B, .prog={prog_size}B @ 0x{prog_start:04X}, total={total_used}/4096B "
        f"({4096 - total_used}B free), SRAM static=0x{bss_end - 0x0100:04X} (stack={0x10E9 - bss_end}B)"
    )


if __name__ == "__main__":
    try:
        check(pathlib.Path(sys.argv[1]))
    except (ValueError, KeyError) as error:
        sys.exit(f"BL6 Thin-Client layout FAILED: {error}")
