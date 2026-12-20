#!/usr/bin/env python3
"""Original 6502 room construction versus native AVR source-state routines.

Both executions get identical explicit video-only ticks at source waits and
the same logical pad inputs. CPU work time, full NMI/audio and interrupts
inside copies are excluded. The complete source CPU/video state is compared.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys

from check_fat import build, write_memory
from check_graphics import GraphicsBus
from check_ppu import reference as video_reference
from emulator import Emulator
from room_vectors import cases
from rom import ROOT, Rom, source_rom, write_if_changed

FUNCTIONS = (
    (0xc9ae, "spy_room_index_c9ae"), (0xc9cb, "spy_room_edge_c9cb"), (0xcbd3, "spy_room_layout_cbd3"),
    (0xcbe5, "spy_room_bit_cbe5"), (0xcbc9, "spy_room_query_cbc9"), (0xcb16, "spy_room_params_cb16"),
    (0xcbaf, "spy_room_exit_cbaf"), (0xcbff, "spy_world_clear_cbff"), (0xc5ae, "spy_room_color_c5ae"),
    (0xc643, "spy_player_colors_c643"), (0xc5d3, "spy_player_palettes_c5d3"),
    (0x8d3d, "spy_room_door_8d3d"), (0x8d44, "spy_room_lock_8d44"), (0xcb11, "spy_room_wait_cb11"),
    (0xc67e, "spy_room_outline_c67e"), (0xc6e4, "spy_room_object_c6e4"),
    (0xc6f7, "spy_room_object_position_c6f7"), (0xc750, "spy_room_object_args_c750"),
    (0xcb30, "spy_room_door_command_cb30"), (0xcb5d, "spy_room_stair_command_cb5d"),
    (0xcb98, "spy_room_exit_draw_cb98"), (0xca96, "spy_room_draw_ca96"), (0xca89, "spy_room_draw_ca89"))
QUERIES = (0, 1, 3, 4, 6, 8, 11, 12)


def reference(MPU, rom, kind, before, video, pads):
    bus = GraphicsBus(rom, before, video, pads)
    cpu = MPU(memory=bus)
    cpu.pc, cpu.a, cpu.x, cpu.y, cpu.p, cpu.sp = FUNCTIONS[kind][0], 0xa5, 0xa5, 0x5a, 0x20, 0xfd
    bus[0x1fe:0x200] = [255, 0x6f]
    waits = samples = 0
    for _ in range(1000000):
        waiting = ((cpu.pc == 0x910a and bus[0x81]) or (cpu.pc == 0x8ff2 and bus[7] & 8) or
                   (cpu.pc in (0xcb11, 0xc683, 0xc6d4, 0xc6dc) and bus[7]) or
                   (cpu.pc == 0x829e and bus[0x84]))
        if waiting:
            registers = bytes([bus.mask])+struct.pack("<H", bus.address)+bytes([bus.last_request])
            after, nt, palette, registers, writes = video_reference(
                MPU, rom, bytes(bus[:2048]), bytes(bus.nametables), bytes(bus.palette), registers)
            bus[:0x160], bus[0x200:2048] = after[:0x160], after[0x200:]
            bus.nametables[:], bus.palette[:] = nt, palette
            bus.mask, bus.address, bus.last_request = registers[0], int.from_bytes(registers[1:3], "little"), registers[3]
            bus.writes.extend(writes)
            waits += 1
        if cpu.pc == 0x80a6: samples += 1
        cpu.step()
        if cpu.pc == 0x7000:
            registers = bytes([bus.mask])+struct.pack("<H", bus.address)+bytes([bus.last_request])
            value = bus[0x57e] if kind == 0 else bus[0x0d] if kind == 8 else cpu.a
            return bytes(bus[:2048]), bytes(bus.nametables)+bytes(bus.palette)+registers, waits, samples, value
    raise AssertionError(("Original room routine did not return", kind, hex(cpu.pc)))


def main(args):
    if args.py65_path: sys.path.insert(0, str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    sources = ("src/room_data.S", "src/room_draw.S", "src/graphics.S", "src/palettes.S", "src/source_data.S",
               "src/ppu_tick.S", "src/state_cache.S", "src/storage_spi.S", "src/storage_fat.S", "src/storage_load.S",
               "src/direction.S", "tests/room_fixture.S")
    paths = (*sources, "src/source_abi.h", "src/state_access.h", "src/ppu_config.h", "data/storage.inc",
             "tools/check_rooms.py", "tools/room_vectors.py", "tools/check_graphics.py", "tools/check_ppu.py")
    hashes = {p: sha256((ROOT / p).read_bytes()).hexdigest() for p in paths}
    directory = {"all":"rooms", "data":"room-data", "render":"room-render"}[args.suite]
    elf, symbols = build(args, directory, (*sources, str(Path(args.kernel).resolve() / "spiram.s")), ("-DSPY_BANKED_STATE=1",))
    rom = Rom.read(source_rom())
    inputs = cases(rom)
    render = {14, 15, 20, 21, 22}
    if args.suite != "all":
        inputs = [row for row in inputs if (row[1] in render) == (args.suite == "render")]
    if args.match: inputs = [row for row in inputs if args.match in row[0]]
    assert inputs, "No selected room cases"
    if args.limit: inputs = inputs[:args.limit]
    results, abi = [], set()
    with Emulator(args.emulator, elf.with_suffix(".uze"), elf.parent / "emulator") as emu:
        emu.command(f"RUN_TO {symbols['main']//2}")
        emu.wait()
        emu.command("SD_RESET")
        emu.command(f"RUN_TO {symbols['room_ready']//2}")
        emu.wait()
        payload = (ROOT / "data/SpyVsSpy.dat").read_bytes()
        assert emu.memory("SPIRAM", 0, len(payload)) == payload
        guards = []
        for start, end in ((len(payload), 0x10000), (0x10800, 0x15000), (0x15824, 0x20000)):
            value = bytes((i*73+(i >> 9)+31) & 255 for i in range(start, end))
            write_memory(emu, "SPIRAM", start, value)
            guards.append((start, value))
        guard_start = 0x120
        internal_guard = bytes((i*29+53) & 255 for i in range(guard_start, 0x1000))
        write_memory(emu, "SRAM", guard_start, internal_guard)
        for index, (name, kind, before, video, pads) in enumerate(inputs):
            after, expected_video, waits, samples, value = reference(MPU, rom, kind, before, video, pads)
            if index:
                emu.command(f"RUN_TO {symbols['room_run']//2}")
                emu.wait()
            write_memory(emu, "SPIRAM", 0x10000, before)
            write_memory(emu, "SPIRAM", 0x15000, video)
            write_memory(emu, "SRAM", symbols["room_kind"] & 65535, bytes([kind, 0, 0, *pads]))
            if kind not in abi:
                emu.command(f"RUN_TO {symbols[FUNCTIONS[kind][1]]//2}")
                emu.wait()
                old = emu.command("READ_REGS")
                emu.command("STEP_OUT")
                emu.wait()
                new = emu.command("READ_REGS")
                for register in (*range(2, 18), 28, 29):
                    assert old["regs"][register] == new["regs"][register], (name, "ABI", register)
                abi.add(kind)
            emu.command(f"RUN_TO {symbols['room_done']//2}")
            emu.wait()
            status = emu.memory("SRAM", symbols["room_status"] & 65535, 1)[0]
            assert status == 0, (name, "Native error", status)
            actual = emu.memory("SPIRAM", 0x10000, 2048)
            assert actual[:0x160]+actual[0x200:] == after[:0x160]+after[0x200:], (
                name, "CPU effects", [(hex(a), actual[a], after[a]) for a in range(2048)
                                      if not 0x160 <= a < 0x200 and actual[a] != after[a]][:16])
            actual_video = emu.memory("SPIRAM", 0x15000, 2084)
            assert actual_video == expected_video, (name, "Video effects", [(hex(a), actual_video[a], expected_video[a])
                                        for a in range(2084) if actual_video[a] != expected_video[a]][:16])
            if kind in QUERIES:
                actual_value = emu.memory("SRAM", symbols["room_value"] & 65535, 1)[0]
                assert actual_value == value, (name, "Query value", actual_value, value)
            assert struct.unpack("<HH", emu.memory("SRAM", symbols["room_waits"] & 65535, 4)) == (waits, samples), (name, "Wait/input boundaries")
            internal = emu.memory("SRAM", guard_start, len(internal_guard))
            for address, (original, actual) in enumerate(zip(internal_guard, internal), guard_start):
                assert original == actual or 0xd1c <= address < 0xe1c or 0xe34 <= address < 0xed4, (name, "Renderer SRAM", hex(address))
            assert emu.command("READ_REGS")["regs"][1] == 0
            results.append({"name": name, "function": FUNCTIONS[kind][1], "video_waits": waits, "pad_samples": samples})
            if index % 100 == 0 or index+1 == len(inputs):
                print(f"PASS: native rooms/{args.suite} {index+1}/{len(inputs)} ({name})", flush=True)
        assert emu.memory("SPIRAM", 0, len(payload)) == payload
        for start, value in guards: assert emu.memory("SPIRAM", start, len(value)) == value, hex(start)
    assert hashes == {p: sha256((ROOT / p).read_bytes()).hexdigest() for p in hashes}
    report = {"passed": True, "rom_sha256": rom.digest, "sources": hashes,
              "scope": __doc__, "suite": args.suite, "cases": len(inputs), "bytes_compared_per_case": 3972,
              "excluded_source_stack": "$0160..$01FF", "call_saved_abi_kinds_checked": sorted(abi),
              "renderer_sram_outside_working_set_preserved": True,
              "external_guard_bytes_verified_including_assets": len(payload)+sum(len(v) for _,v in guards),
              "fixture_elf_sha256": sha256(elf.read_bytes()).hexdigest(),
              "vectors_sha256": sha256(b"".join(name.encode()+b"\0"+bytes([kind])+before+video+pads
                                                for name,kind,before,video,pads in inputs)).hexdigest(), "results": results}
    write_if_changed(elf.parent / ("quick-report.json" if args.limit or args.match else "report.json"), json.dumps(report, indent=2)+"\n")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--emulator", required=True)
    p.add_argument("--packrom", required=True)
    p.add_argument("--kernel", required=True)
    p.add_argument("--py65-path")
    p.add_argument("--avr-prefix", default="avr-")
    p.add_argument("--limit", type=int)
    p.add_argument("--suite", choices=("all", "data", "render"), default="all")
    p.add_argument("--match", help="Debug name filter; writes only quick-report.json")
    main(p.parse_args())
