#!/usr/bin/env python3
"""Correctness and exact-cycle benchmark for Popeye Mode 13 blitters."""
from __future__ import annotations

import argparse
import csv
import importlib.util
import random
import re
import shutil
import statistics
import subprocess
import tempfile
from pathlib import Path

from avr_cycle_sim import Cpu, Program

SYMBOLS = {
    "sprites": 0x0200,
    "sprites_tile_banks": 0x0300,
    "ram_tiles": 0x0100,
    "PaletteExtendedToStandardTable": 0x6000,
    "PaletteStandardToExtendedTable": 0x6100,
    "BlitCodeToStandardTable": 0x6200,
    "BlitCodeFlipTable": 0x6300,
}
SOURCE_BASE = 0x4000
DEST_BASE = SYMBOLS["ram_tiles"]


def load_validation(root: Path):
    path = root / "tools" / "validate_mode13_blitter.py"
    spec = importlib.util.spec_from_file_location("popeye_blitter_validation", path)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"cannot load {path}")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def parse_array(text: str, name: str) -> bytes:
    match = re.search(
        rf"const uint8_t {re.escape(name)}\[\d+\] PROGMEM = \{{(.*?)\}};",
        text,
        re.S,
    )
    if not match:
        raise RuntimeError(f"array not found: {name}")
    return bytes(int(value, 0) for value in re.findall(r"0x[0-9A-Fa-f]+|\b\d+\b", match.group(1)))


def fast_to_standard(blob: bytes, ext_to_std: dict[int, int]) -> bytes:
    output = bytearray()
    for code in blob:
        if code < 225:
            output.append(ext_to_std[code])
        elif code < 240:
            output.append((code - 225) | 0xF0)
        elif code < 255:
            output.append(((code - 240) << 4) | 0x0F)
        else:
            output.append(0xFF)
    return bytes(output)


def standard_to_fast(blob: bytes, std_to_ext: dict[int, int]) -> bytes:
    output = bytearray()
    for pair in blob:
        low, high = pair & 0x0F, pair >> 4
        if low == 15 and high == 15:
            output.append(255)
        elif high == 15:
            output.append(225 + low)
        elif low == 15:
            output.append(240 + high)
        else:
            output.append(std_to_ext[pair])
    return bytes(output)


def code_to_standard_table(ext_to_std: dict[int, int]) -> bytes:
    return fast_to_standard(bytes(range(256)), ext_to_std)


class BlitterRunner:
    def __init__(self, path: Path, source_format: str, validation):
        self.path = path
        self.source_format = source_format
        self.validation = validation
        self.program = Program(path, SYMBOLS)
        self.code_table = code_to_standard_table(validation.EXT_TO_STD)
        self.flip_table = bytearray()
        for code in range(256):
            standard = self.code_table[code]
            swapped = ((standard & 0x0F) << 4) | (standard >> 4)
            if code < 225:
                self.flip_table.append(validation.STD_TO_EXT[swapped])
            elif code < 240:
                self.flip_table.append(240 + (code - 225))
            elif code < 255:
                self.flip_table.append(225 + (code - 240))
            else:
                self.flip_table.append(255)

    def run(self, standard_source: bytes, destination: bytes, *, dx: int, dy: int,
            xtile: int, ytile: int, flip_x: bool, flip_y: bool,
            tile_index: int = 0, bank: int = 0, extra_flags: int = 0) -> tuple[int, bytearray]:
        cpu = Cpu(self.program)
        source = standard_source if self.source_format == "standard" else standard_to_fast(
            standard_source, self.validation.STD_TO_EXT
        )
        address=SOURCE_BASE+tile_index*32
        cpu.flash[address:address + 32] = source
        for index in range(256):
            cpu.flash[SYMBOLS["PaletteExtendedToStandardTable"] + index] = \
                self.validation.EXT_TO_STD.get(index, 0)
            cpu.flash[SYMBOLS["PaletteStandardToExtendedTable"] + index] = \
                self.validation.STD_TO_EXT.get(index, 0)
        cpu.flash[SYMBOLS["BlitCodeToStandardTable"]:
                  SYMBOLS["BlitCodeToStandardTable"] + 256] = self.code_table
        cpu.flash[SYMBOLS["BlitCodeFlipTable"]:
                  SYMBOLS["BlitCodeFlipTable"] + 256] = self.flip_table

        cpu.sram[SYMBOLS["sprites_tile_banks"]+bank*2] = SOURCE_BASE & 0xFF
        cpu.sram[SYMBOLS["sprites_tile_banks"]+bank*2 + 1] = SOURCE_BASE >> 8
        cpu.sram[SYMBOLS["sprites"] + 2] = tile_index
        cpu.sram[SYMBOLS["sprites"] + 3] = int(flip_x) | (int(flip_y) << 1) | (bank<<6) | extra_flags
        cpu.sram[DEST_BASE:DEST_BASE + 32] = destination

        cpu.r[24] = 0
        cpu.r[22] = 0
        cpu.r[21] = ytile
        cpu.r[20] = xtile
        cpu.r[19] = dy
        cpu.r[18] = dx
        cycles = cpu.run("BlitSpriteExtended")
        return cycles, bytearray(cpu.sram[DEST_BASE:DEST_BASE + 32])


def percentile(values: list[int], fraction: float) -> int:
    ordered = sorted(values)
    return ordered[min(len(ordered) - 1, int(fraction * len(ordered)))]


def metrics(values: list[int]) -> dict[str, float | int]:
    return {
        "mean": round(statistics.mean(values), 1),
        "median": int(statistics.median(values)),
        "p95": percentile(values, 0.95),
        "max": max(values),
    }


def object_text_size(source: Path) -> int | None:
    clang = shutil.which("clang")
    size_tool = shutil.which("size")
    if not clang or not size_tool:
        return None
    with tempfile.TemporaryDirectory() as temp:
        obj = Path(temp) / "blitter.o"
        subprocess.run(
            [clang, "--target=avr", "-mmcu=atmega644", "-c", str(source), "-o", str(obj)],
            check=True,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        output = subprocess.check_output([size_tool, str(obj)], text=True).splitlines()
        if len(output) < 2:
            return None
        return int(output[1].split()[0])


def validate_runner(runner: BlitterRunner, validation, samples: int) -> int:
    rng = random.Random(0x504F5045 ^ samples)
    cases = 0
    for _ in range(samples):
        source = bytes(rng.randrange(256) for _ in range(32))
        destination = bytearray(
            validation.STD_TO_EXT[rng.randrange(15) | (rng.randrange(15) << 4)]
            for _ in range(32)
        )
        for dx in range(8):
            for dy in range(8):
                for xtile in range(2):
                    for ytile in range(2):
                        for flip_x in (False, True):
                            for flip_y in (False, True):
                                expected = validation.reference(
                                    source, destination, dx, dy, xtile, ytile, flip_x, flip_y
                                )
                                _, actual = runner.run(
                                    source, destination, dx=dx, dy=dy,
                                    xtile=xtile, ytile=ytile,
                                    flip_x=flip_x, flip_y=flip_y,
                                )
                                if actual != expected:
                                    raise AssertionError(
                                        f"{runner.path.name} mismatch: dx={dx} dy={dy} "
                                        f"xtile={xtile} ytile={ytile} flip_x={flip_x} flip_y={flip_y}"
                                    )
                                cases += 1
    return cases


def complete_sprite_cycles(runner: BlitterRunner, tile: bytes, dx: int, dy: int,
                           flip_x: bool, flip_y: bool, destination: bytes) -> int:
    total = 0
    x_tiles = 1 if dx == 0 else 2
    y_tiles = 1 if dy == 0 else 2
    for ytile in range(y_tiles):
        for xtile in range(x_tiles):
            cycles, _ = runner.run(
                tile, destination, dx=dx, dy=dy,
                xtile=xtile, ytile=ytile,
                flip_x=flip_x, flip_y=flip_y,
            )
            total += cycles
    return total



