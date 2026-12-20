#!/usr/bin/env python3
"""Native graphics submission versus original 6502 with controlled video waits.

The wait adapter applies only $930C, not a full timed NMI/audio interrupt. Both
implementations receive identical video-service and controller input boundaries.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import random
import struct
import sys

from check_fat import build, write_memory
from check_ppu import VideoMemory, reference as video_reference
from emulator import Emulator
from rom import ROOT, Rom, source_rom, write_if_changed

ROUTINES = (0x8f37, 0x900e, 0x9111, 0x90cb, 0x9130, 0x91bc, 0x8407, 0x8341,
            0xd664, 0xd708, 0xd654, 0xd654, 0x8a19, 0x8b98, 0x9b82, 0x9b9b, 0x9bb4, 0xdbeb, 0x9b55,
            0xc539, 0xc56e, 0xc57e, 0xc58e, 0xfe9e, 0xfe6e, 0xfef8, 0xff19, 0xff3c, 0xfe44, 0xfebe, 0x8f87, 0x8542)


def busy_loop_cycles(MPU, rom):
    result = {}
    for start, end in ((0xfe56, 0xfe5d), (0xfedc, 0xfeec)):
        bus = list(bytes(0x8000)+rom.prg)
        cpu = MPU(memory=bus)
        cpu.pc = start
        initial = cpu.processorCycles
        while cpu.pc != end: cpu.step()
        assert bytes(bus) == bytes(0x8000)+rom.prg, "Busy-loop probe changed memory"
        result[start] = cpu.processorCycles-initial
    assert result == {0xfe56: 1793, 0xfedc: 115329}, result
    return result


class GraphicsBus(VideoMemory):
    def __init__(self, rom, before, video, pads):
        super().__init__(rom, before, video[:2048], video[2048:2080], video[2080:])
        self.pads, self.pad_index = pads, [0, 0]
        self.last_request = video[2083]

    def __getitem__(self, address):
        if isinstance(address, int):
            if address < 0x2000:
                address &= 2047
            elif address in (0x4016, 0x4017):
                port = address-0x4016
                i = self.pad_index[port]
                self.pad_index[port] += 1
                if i >= 8: return 1
                return ((self.pads[port] >> (7-i)) & 1) | (((self.pads[2] >> (7-i)) & 1) << 1 if port else 0)
        return super().__getitem__(address)

    def __setitem__(self, address, value):
        if isinstance(address, int):
            if address < 0x2000:
                address &= 2047
            elif address >= 0x8000:
                return
            elif address == 0x4016 and value & 1:
                self.pad_index = [0, 0]
        super().__setitem__(address, value)


def reference(MPU, rom, kind, selector, before, video, pads):
    bus = GraphicsBus(rom, before, video, pads)
    cpu = MPU(memory=bus)
    cpu.pc, cpu.a, cpu.x, cpu.y, cpu.p, cpu.sp = ROUTINES[kind], selector, 0xa5, 0x5a, 0x20, 0xfd
    bus[0x1fe:0x200] = [255, 0x6f]
    waits = samples = 0
    delay_counts = [0, 0]
    delay_cycles = 0
    title_phase = 0
    for _ in range(500000):
        delay = cpu.pc in (0xfe56, 0xfedc)
        if delay:
            delay_counts[cpu.pc == 0xfedc] += 1
            delay_cycles += (1793 if cpu.pc == 0xfe56 else 115329)
        if delay or (cpu.pc == 0x910a and bus[0x81]) or (cpu.pc == 0x8ff2 and bus[7] & 8):
            registers = bytes([bus.mask])+struct.pack("<H", bus.address)+bytes([bus.last_request])
            after, nt, palette, registers, writes = video_reference(
                MPU, rom, bytes(bus[:2048]), bytes(bus.nametables), bytes(bus.palette), registers)
            # Preserve the outer source call stack; the independent video oracle
            # uses its own sentinel stack, which is not native game state.
            bus[:0x160] = after[:0x160]
            bus[0x200:2048] = after[0x200:]
            bus.nametables[:], bus.palette[:] = nt, palette
            bus.mask, bus.address, bus.last_request = registers[0], int.from_bytes(registers[1:3], "little"), registers[3]
            bus.writes.extend(writes)
            waits += 1
        if cpu.pc == 0x80a6:
            samples += 1
        cpu.step()
        if cpu.pc == 0x7000:
            if kind == 11 and title_phase < 2:
                title_phase += 1
                cpu.pc, cpu.a, cpu.sp = 0x8f37, (2 if title_phase == 1 else 7), 0xfd
                bus[0x1fe:0x200] = [255, 0x6f]
                continue
            if kind == 11:
                while bus[7]:
                    registers = bytes([bus.mask])+struct.pack("<H", bus.address)+bytes([bus.last_request])
                    after, nt, palette, registers, _ = video_reference(MPU, rom, bytes(bus[:2048]), bytes(bus.nametables), bytes(bus.palette), registers)
                    bus[:0x160], bus[0x200:2048] = after[:0x160], after[0x200:]
                    bus.nametables[:], bus.palette[:] = nt, palette
                    bus.mask, bus.address, bus.last_request = registers[0], int.from_bytes(registers[1:3], "little"), registers[3]
                    waits += 1
            registers = bytes([bus.mask])+struct.pack("<H", bus.address)+bytes([bus.last_request])
            return bytes(bus[:2048]), bytes(bus.nametables)+bytes(bus.palette)+registers, waits, samples, (*delay_counts, delay_cycles)
    raise AssertionError(("Original graphics routine failed to return", kind, selector, hex(cpu.pc)))


def cases(rom):
    rng = random.Random(0x8f37)
    result = []
    def add(name, kind=0, selector=9, patch=None):
        before = bytearray(rng.randbytes(2048))
        before[0], before[1], before[7], before[0x81] = 0x10, 0x1e, 0, 0
        before[0x6c:0x71] = bytes([12, 7, 0x41, 2, 0])
        before[0x7b] = 0
        before[0x400:0x40c] = b"03:45\x8012:34\x80"
        if patch:
            for address, value in patch.items(): before[address] = value
        nt = rng.randbytes(2048)
        palette = bytearray(b & 63 for b in rng.randbytes(32))
        for index in (0, 4, 8, 12): palette[index+16] = palette[index]
        video = nt+palette+bytes([0x1e, 0, 0, 0])
        pads = bytes([len(result)*37 & 255, len(result)*73 & 255, len(result)*19 & 255])
        result.append((name, kind, selector, bytes(before), video, pads))
    for selector in range(17):
        patch = {}
        if selector == 1: patch = {7: 0x1e, 0x81: 48}
        if selector in (5, 6): patch = {0x6c: 0x45, 0x6d: 0xc3}
        if selector == 14: patch = {0x6f: 0x3a, 0x70: 0xe6}
        if selector == 15: patch = {0x6e: 0x3f, 0x6f: 0xd7}
        if selector == 16: patch = {0x6e: 0xef, 0x6f: 0xd7, 0x70: 2}
        add(f"service-{selector:02x}", selector=selector, patch=patch)
    for kind in (8, 9, 10, 11):
        add(f"title-{kind}", kind)
        if kind == 11:
            name, k, sel, before, video, pads = result[-1]
            before = bytearray(2048)
            before[0], before[1], before[7] = 0x88, 0x1e, 0x0e
            for i in range(0x300, 0x400, 4): before[i] = 0xf0
            nt = (bytes([255])*960+bytes(64))*2
            video = nt+bytes([15])*32+bytes([0x1e, 0, 0, 0])
            result[-1] = (name, k, sel, bytes(before), video, pads)
    for kind in (1, 2):
        for x in range(256):
            add(f"arithmetic-{kind}-{x}", kind, patch={0x6c: x, 0x6d: (x*73+19) & 255, 0x6e: x*11 & 255})
        for x in (0, 1, 2, 3, 31, 32, 63, 64, 127, 128, 191, 192, 254, 255):
            for y in (0, 1, 2, 3, 31, 32, 63, 64, 127, 128, 191, 192, 254, 255):
                add(f"arithmetic-{kind}-{x}-{y}", kind, patch={0x6c: x, 0x6d: y, 0x6e: (x+y*7) & 255})
    for count in range(256):
        add(f"submit-count-{count}", 3, patch={0x81: count, 0x6c: count, 0x6d: (255-count), 7: 0xff if count == 48 else 0})
        add(f"sprite-count-{count}", selector=8, patch={0x7b: count, 0x6c: count, 0x6d: (255-count)})
        add(f"metasprite-count-{count}", selector=15, patch={0x7b: count, 0x6e: 0x3f, 0x6f: 0xd7})
    for record in range(124):
        pointer = int.from_bytes(rom.prg[0x2865+record*2:0x2867+record*2], "little")
        for count in (0, 63, 64, 255):
            add(f"metasprite-record-{record}-count-{count}", selector=15,
                patch={0x7b: count, 0x6c: record*37 & 255, 0x6d: record*19 & 255,
                       0x6e: pointer & 255, 0x6f: pointer >> 8})
    for command in range(29):
        block = bytes([command])+bytes((i*37+11) & 255 for i in range(25))
        for x, y in ((0, 0), (31, 29), (128, 255), (255, 128)):
            for count in (0, 48):
                add(f"rectangle-{command}-{x}-{y}-{count}", 5,
                    patch={**dict(enumerate(block, 0x600)), 0x6c: x, 0x6d: y, 0x6e: 0,
                           0x6f: 6, 0x70: (x+y) & 3, 0x81: count, 7: 0x8e if count else 0})
    for length in (0, 1, 5, 16, 17, 48, 255):
        text = bytes((i*17+11) & 127 for i in range(length))+b"\x80"
        for count in (0, 48):
            add(f"text-{length}-{count}", 4, patch={**dict(enumerate(text, 0x600)),
                0x6f: 0, 0x70: 6, 0x6e: 2, 0x81: count, 7: 0xff if count else 0})
    for phase in (0, 59, 60, 61, 127, 128, 255):
        add(f"clock-hud-{phase}", 7, patch={0x0c: phase, 0x1d: 0x80, 0x3d: 0x80})
    add("hud", 6)
    return result


def sprite_cases():
    rng = random.Random(0x8a19)
    result = []
    def add(name, kind, patch):
        before = bytearray(rng.randbytes(2048))
        # Give otherwise unrelated players no active object/sprite work.
        before[0x1d] = before[0x3d] = before[0x2a] = before[0x4a] = 0
        before[0x7b] = 0
        for address, value in patch.items(): before[address] = value
        palette = bytearray(b & 63 for b in rng.randbytes(32))
        for index in (0, 4, 8, 12): palette[index+16] = palette[index]
        video = rng.randbytes(2048)+palette+bytes([0x1e, 0, 0, 0])
        pads = bytes([len(result)*37 & 255, len(result)*73 & 255, len(result)*19 & 255])
        result.append((name, kind, 0, bytes(before), video, pads))
    for command in range(216):
        for count in (0, 63, 64, 255):
            add(f"draw-{command}-{count}", 12,
                {0x69: command, 0x67: command*37 & 255, 0x68: command*19 & 255, 0x7b: count})
    for count in range(256):
        add(f"compound-count-{count}", 12, {0x69: 0x3d, 0x67: 255, 0x68: 0, 0x7b: count})
    for item in range(14):
        for direction in range(16):
            add(f"held-{item}-{direction}", 13,
                {0x1d: 0x80, 0x3d: 0x80, 0x2a: item, 0x4a: item, 0x25: direction, 0x45: direction,
                 0x1e: item*19 & 255, 0x3e: item*29 & 255, 0x1f: direction*17 & 255,
                 0x3f: direction*37 & 255, 0x7b: (item+direction)*19 & 255})
    for flags in range(256):
        add(f"held-flags-{flags}", 13,
            {0x1d: flags, 0x3d: flags ^ 0x80, 0x2a: 1+flags%12, 0x4a: 1+(flags*7)%12,
             0x25: (1, 2, 4, 8)[flags & 3], 0x45: (8, 4, 2, 1)[flags & 3], 0x7b: flags})
        for kind, offset in ((14, 0), (15, 32)):
            add(f"player-{kind}-{flags}", kind,
                {0x1d+offset: flags, 0x31+offset: flags%216,
                 0x35+offset: flags*19 & 255, 0x36+offset: flags*29 & 255, 0x7b: flags})
        add(f"projection-{flags}", 16,
            {0x8b: flags, 0x1e: flags, 0x1f: flags*37 & 255, 0x3e: 255-flags, 0x3f: flags*19 & 255})
    return result


def main(args):
    args.frame_batch = getattr(args, 'frame_batch', False)
    args.ram13_batch = getattr(args, 'ram13_batch', False)
    assert not args.ram13_batch or args.frame_batch,'--ram13-batch requires --frame-batch'
    if args.py65_path: sys.path.insert(0, str(Path(args.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    sources = ("src/graphics.S", "src/source_data.S", "src/ppu_tick.S", "src/state_cache.S", "src/storage_spi.S",
               "src/storage_fat.S", "src/storage_load.S", "src/gameplay.S", "src/direction.S", "src/sprite_producers.S",
               "src/map_sprites.S", "src/palettes.S", "tests/graphics_fixture.S")
    if args.frame_batch:
        from generate_frame_graphics import generate
        generate()
        sources = ('data/frame-game/graphics.S', *sources[1:])
    hashes = {p: sha256((ROOT / p).read_bytes()).hexdigest() for p in
              (*sources, "src/state_access.h", "src/ppu_config.h", "data/storage.inc", "tools/check_graphics.py",
               "tools/sprite_vectors.py", "tools/palette_vectors.py")}
    name = {"graphics": "graphics", "sprites": "sprite-producers", "maps": "map-sprites", "palettes": "palettes"}[args.suite]
    if args.frame_batch:
        name += '-frame-batch'
        hashes['tools/generate_frame_graphics.py'] = sha256((ROOT/'tools/generate_frame_graphics.py').read_bytes()).hexdigest()
    flags=("-DSPY_BANKED_STATE=1", "-I../src")
    if args.ram13_batch:
        name += '-ram13'
        flags+=('-DSPY_GFX_R13_SCRATCH=1',)
        hashes['src/ram13_config.h']=sha256((ROOT/'src/ram13_config.h').read_bytes()).hexdigest()
    elf, symbols = build(args, name, (*sources, str(Path(args.kernel).resolve() / "spiram.s")), flags)
    rom = Rom.read(source_rom())
    busy_cycles = busy_loop_cycles(MPU, rom)
    if args.suite == "palettes":
        from palette_vectors import cases as palette_cases
        inputs = palette_cases(rom)
    elif args.suite == "maps":
        from sprite_vectors import map_cases
        inputs = map_cases()
    else:
        inputs = cases(rom) if args.suite == "graphics" else sprite_cases()
    if args.frame_batch:
        assert args.suite == 'graphics'
        inputs = [row for row in inputs if row[1] == 0 and row[2] in (7, 8, 15)]
        for pointer in (0x8000,0x80ff,0xfefc,0xfeff,0xff00):
            for count in ((0,1,6,7,8,57,58,62,63) if args.ram13_batch else (0,1,63)):
                name,kind,selector,before,video,pads=next(row for row in inputs if row[2]==15)
                before=bytearray(before);before[0x6e:0x70]=pointer.to_bytes(2,'little');before[0x7b]=count
                inputs.append((f'ROM-boundary-{pointer:04x}-{count}',kind,selector,bytes(before),video,pads))
    if args.limit: inputs = inputs[:args.limit]
    results = []
    abi_checked = set()
    with Emulator(args.emulator, elf.with_suffix(".uze"), elf.parent / "emulator") as emu:
        emu.command(f"RUN_TO {symbols['main']//2}")
        emu.wait()
        emu.command("SD_RESET")
        emu.command(f"RUN_TO {symbols['gfx_ready']//2}")
        emu.wait()
        payload = (ROOT / "data/SpyVsSpy.dat").read_bytes()
        assert emu.memory("SPIRAM", 0, len(payload)) == payload
        external_guards = []
        for start, end in ((len(payload), 0x10000), (0x10800, 0x15000), (0x15824, 0x20000)):
            value = bytes((i*73+(i >> 9)+31) & 255 for i in range(start, end))
            write_memory(emu, "SPIRAM", start, value)
            external_guards.append((start, value))
        guard_start = 0x120
        if args.frame_batch:
            guard_start = max(guard_start, symbols['__bss_end'] & 65535)
        internal_guard = bytes((i*29+53) & 255 for i in range(guard_start, 0x1000))
        write_memory(emu, "SRAM", guard_start, internal_guard)
        for index, (name, kind, selector, before, video, pads) in enumerate(inputs):
            after, expected_video, waits, samples, delays = reference(MPU, rom, kind, selector, before, video, pads)
            if kind == 11:
                from title_assets import decode_title
                decoded = decode_title(rom)
                assert expected_video[:1024] == decoded["nametable"], "Original title queue differs from ROM decoder"
                assert after[0x200:0x200+len(decoded["oam"])] == decoded["oam"], "Original title OAM differs"
            if index:
                emu.command(f"RUN_TO {symbols['gfx_run']//2}")
                emu.wait()
            write_memory(emu, "SPIRAM", 0x10000, before)
            write_memory(emu, "SPIRAM", 0x15000, video)
            write_memory(emu, "SRAM", symbols['gfx_kind'] & 65535, bytes([kind, selector, 0, *pads]))
            if kind not in abi_checked:
                public = ("spy_gfx_service_8f37", "spy_gfx_attribute_900e", "spy_gfx_address_9111", "spy_gfx_submit_90cb",
                          "spy_gfx_text_9130", "spy_gfx_rectangle_91bc", "spy_gfx_hud_8407", "spy_clock_8341",
                          "spy_gfx_title_background_d664", "spy_gfx_title_sprites_d708", "spy_gfx_title_d654", "spy_gfx_title_d654",
                          "spy_source_draw_8a19", "spy_source_held_8b98", "spy_source_player_9b82", "spy_source_player_9b9b",
                          "spy_source_project_9bb4", "spy_source_map_dbeb", "spy_source_sprites_9b55",
                          "spy_palette_select_c539", "spy_palette_bg_c56e", "spy_palette_sprites_c57e", "spy_palette_submit_c58e",
                          "spy_palette_clamp_fe9e", "spy_palette_darken_fe6e", "spy_palette_save_fef8", "spy_palette_brighten_ff19",
                          "spy_palette_restore_ff3c", "spy_palette_fade_out_fe44", "spy_palette_fade_in_febe",
                          "spy_palette_clear_8f87", "spy_scene_clear_8542")[kind]
                emu.command(f"RUN_TO {symbols[public]//2}")
                emu.wait()
                old = emu.command("READ_REGS")
                emu.command("STEP_OUT")
                emu.wait()
                new = emu.command("READ_REGS")
                for register in (*range(2, 18), 28, 29):
                    assert old["regs"][register] == new["regs"][register], (name, "ABI", register)
                abi_checked.add(kind)
            emu.command(f"RUN_TO {symbols['gfx_done']//2}")
            emu.wait()
            status = emu.memory("SRAM", symbols['gfx_status'] & 65535, 1)
            assert status == b"\0", (name, "native failure", list(status))
            actual = emu.memory("SPIRAM", 0x10000, 2048)
            assert actual[:0x160]+actual[0x200:] == after[:0x160]+after[0x200:], (
                name, "CPU effects", [(hex(a), actual[a], after[a]) for a in range(2048)
                                      if not 0x160 <= a < 0x200 and actual[a] != after[a]][:16])
            actual_video = emu.memory("SPIRAM", 0x15000, 2084)
            assert actual_video == expected_video, (name, "video effects", [(hex(a), actual_video[a], expected_video[a])
                                            for a in range(2084) if actual_video[a] != expected_video[a]][:16])
            counters = struct.unpack("<HH", emu.memory("SRAM", symbols['gfx_waits'] & 65535, 4))
            assert counters == (waits, samples), (name, "boundary counts", counters, waits, samples)
            actual_delays = emu.memory("SRAM", symbols['gfx_delays'] & 65535, 7)
            assert (*struct.unpack("<HH", actual_delays[:4]), int.from_bytes(actual_delays[4:], "little")) == delays, (name, "busy-loop callbacks")
            internal = emu.memory("SRAM", guard_start, len(internal_guard))
            for address, (original, actual) in enumerate(zip(internal_guard, internal), guard_start):
                if args.frame_batch and (symbols['spy_frame_oam_batch'] & 65535) <= address < (symbols['spy_frame_oam_batch'] & 65535)+(28 if args.ram13_batch else 16):
                    continue
                assert original == actual or 0xd1c <= address < 0xe1c or 0xe34 <= address < 0xed4, (name, "renderer RAM", hex(address))
            assert emu.command("READ_REGS")["regs"][1] == 0
            results.append({"name": name, "kind": kind, "selector": selector, "video_waits": waits, "pad_samples": samples,
                            "busy_delays": delays[:2], "busy_loop_cycles": delays[2]})
            if index % 100 == 0 or index+1 == len(inputs):
                print(f"PASS: native {args.suite} cases {index+1}/{len(inputs)} ({name})", flush=True)
        assert emu.memory("SPIRAM", 0, len(payload)) == payload
        for start, value in external_guards:
            assert emu.memory("SPIRAM", start, len(value)) == value, ("Out-of-range graphics write", hex(start))
    assert hashes == {p: sha256((ROOT / p).read_bytes()).hexdigest() for p in hashes}
    report = {"passed": True, "rom_sha256": rom.digest, "cases": len(inputs), "sources": hashes,
              "scope": "native source graphics CPU/video effects with identical explicit video-only wait ticks and pad samples; source CPU work time, enclosing NMI/audio and mid-publication interruption excluded",
              "excluded_source_stack": "$0160..$01FF", "bytes_compared_per_case": 1888+2084,
              "results": results}
    report["call_saved_abi_kinds_checked"] = sorted(abi_checked)
    report["renderer_sram_outside_working_set_preserved"] = True
    if args.ram13_batch:
        assert symbols['spy_frame_oam_batch']==0x9e2
        report['ram13_batch_bytes']=28
        report['ram13_palette_scratch_only']=True
    report["external_guard_bytes_verified_including_assets"] = len(payload)+sum(len(v) for _, v in external_guards)
    report["suite"] = args.suite
    report["original_busy_loop_cycles_measured"] = {f"{a:04X}": n for a, n in busy_cycles.items()}
    report["vectors_sha256"] = sha256(b"".join(name.encode()+b"\0"+bytes([kind, selector])+before+video+pads
                                              for name, kind, selector, before, video, pads in inputs)).hexdigest()
    write_if_changed(elf.parent / ("quick-report.json" if args.limit else "report.json"), json.dumps(report, indent=2)+"\n")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--emulator", required=True)
    p.add_argument("--packrom", required=True)
    p.add_argument("--kernel", required=True)
    p.add_argument("--py65-path")
    p.add_argument("--avr-prefix", default="avr-")
    p.add_argument("--limit", type=int, help="Debug subset; writes only quick-report.json")
    p.add_argument("--suite", choices=("graphics", "sprites", "maps", "palettes"), default="graphics")
    p.add_argument("--frame-batch", action="store_true", help="Verify frame-native batched OAM against the original ROM")
    p.add_argument("--ram13-batch", action="store_true", help="Verify the seven-record batch in unused Mode 13 palette slots")
    main(p.parse_args())
