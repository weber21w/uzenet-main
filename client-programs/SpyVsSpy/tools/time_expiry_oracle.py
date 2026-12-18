"""Expiry/stage oracle with ordered I/O and instruction-boundary work observations.

The AVR fixture calls linked native functions selected by the host. It never
fetches/dispatches original opcodes. Original instructions execute only in the
desktop reference. Video-only waits/fades exclude full source/NMI timing.
Native F11D loops execute fully; the reference caches literal ROM loop traces
for repeated no-NMI inputs, comparing cycle/PC counts and a rolling state digest.
"""
from hashlib import sha256
from functools import lru_cache
import json
from pathlib import Path
import struct

from check_fat import build, write_memory
from check_graphics import GraphicsBus
from check_ppu import reference as video_reference
from emulator import Emulator
from rom import ROOT, Rom, source_rom, write_if_changed


class WorkEmulator(Emulator):
    def wait(self):
        while True:
            try:return super().wait()
            except TimeoutError:
                if self.process.poll() is not None:raise
                print('Native call still live after observation timeout; continuing the same process',flush=True)


class ActionBus(GraphicsBus):
    def __init__(self,rom,before,video,pads,apu_seed):
        super().__init__(rom,before,video,pads)
        self.apu_seed=apu_seed;self.io=[];self.direct_io=False
    def __getitem__(self,address):
        if address==0x4015:
            if self.direct_io:self.io.append((0,0x15,0x40,self.apu_seed))
            return self.apu_seed
        return super().__getitem__(address)
    def __setitem__(self,address,value):
        if self.direct_io and isinstance(address,int) and (address==0x2000 or 0x4000<=address<=0x4017):
            self.io.append((1,address&255,address>>8,value))
        super().__setitem__(address,value)



def rol32(value, bits):
    bits %= 32
    return ((value << bits) | (value >> ((32-bits) % 32))) & 0xffffffff


@lru_cache(maxsize=64)
def delay_trace(prg, scratch):
    # Execute every original instruction once per distinct initial scratch.
    # There is no NMI or graphics/audio call inside this literal ROM loop.
    from py65.devices.mpu6502 import MPU
    memory = [0]*65536; memory[0x8000:] = prg
    memory[0x8c:0x8f] = scratch
    memory[0x1fe:0x200] = [255, 0x6f]
    cpu = MPU(memory=memory); cpu.pc = 0xf11d; cpu.sp = 0xfd
    calls = digest = 0; counts = [0]*16
    while cpu.pc != 0x7000:
        pc = cpu.pc; old = cpu.processorCycles
        assert 0xf11d <= pc <= 0xf13b and (pc-0xf11d)%2 == 0
        cpu.step(); cycles = cpu.processorCycles-old
        digest = rol32(digest,1) ^ (pc&255) ^ cycles ^ cpu.a ^ memory[0x8c] ^ (memory[0x8d]<<8) ^ (memory[0x8e]<<16)
        counts[(pc-0xf11d)//2] += 1; calls += 1
        assert calls < 2000000
    assert cpu.processorCycles == 5033815 and calls == 1374488 and memory[0x8c:0x8f] == [0,0,0]
    return cpu.processorCycles,calls,digest,tuple(counts),cpu.a,cpu.p&0x82


def reference(MPU, rom, spec, actor, argument, before, video, pads, *, extra_waits=(), apu_seed=0):
    address, symbol, query = spec[:3]
    assert len(pads)%3==0 and 3<=len(pads)<=12288
    bus = ActionBus(rom, before, video, pads[:3],apu_seed)
    cpu = MPU(memory=bus)
    cpu.pc, cpu.a, cpu.x, cpu.y, cpu.p, cpu.sp = address, 0xa5, actor, argument, 0x20, 0xfd
    if len(spec)>3 and spec[3]=="a": cpu.a=argument
    bus[0x1fe:0x200] = [255, 0x6f]
    waits = samples = 0
    delays = [0,0,0]
    work = [0,0,0,[0]*16]
    for _ in range(3000000):
        delay = cpu.pc in (0xfe56,0xfedc)
        if delay:
            delays[cpu.pc == 0xfedc] += 1
            delays[2] += 1793 if cpu.pc == 0xfe56 else 115329
        waiting = (delay or (cpu.pc in (*extra_waits,0x8284,0x828c) and bus[7]) or (cpu.pc == 0x910a and bus[0x81]) or (cpu.pc == 0x8ff2 and bus[7] & 8) or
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
        if cpu.pc == 0x80a6:
            index=min(samples,len(pads)//3-1)*3
            bus.pads=pads[index:index+3]
            samples+=1
        bus.direct_io = 0xd145 <= cpu.pc < 0xd234
        if cpu.pc == 0xf11d:
            cycles,calls,digest,counts,a,zn = delay_trace(rom.prg,tuple(bus[0x8c:0x8f]))
            work[0] += cycles; work[1] += calls
            work[2] = rol32(work[2],calls) ^ digest
            work[3] = [x+y for x,y in zip(work[3],counts)]
            bus[0x8c:0x8f] = [0,0,0]
            cpu.a = a; cpu.p = (cpu.p & ~0x82) | zn
            cpu.pc = (cpu.stPopWord()+1)&65535
            cpu.processorCycles += cycles
        else:
            cpu.step()
        if cpu.pc == 0x7000:
            registers = bytes([bus.mask])+struct.pack("<H", bus.address)+bytes([bus.last_request])
            value = cpu.a if query == "a" else bus[query] if isinstance(query, int) else None
            return bytes(bus[:2048]), bytes(bus.nametables)+bytes(bus.palette)+registers, waits, samples, value, tuple(delays), bus.io, work
    raise AssertionError(("Original routine did not return", symbol, actor, hex(cpu.pc)))


def run(args, name, sources, functions, inputs, extra_paths=(), *, extra_flags=()):
    from py65.devices.mpu6502 import MPU
    paths = (*sources, "src/source_abi.h", "src/state_access.h", "src/ppu_config.h", "data/storage.inc",
             "tools/time_expiry_oracle.py", "tools/check_graphics.py", "tools/check_ppu.py", *extra_paths)
    hashes = {p: sha256((ROOT / p).read_bytes()).hexdigest() for p in paths}
    roots = "-Wl,"+",".join("--undefined="+s[1] for s in functions)
    elf, symbols = build(args, name, (*sources, str(Path(args.kernel).resolve() / "spiram.s")),
                         ("-DSPY_BANKED_STATE=1", roots, *extra_flags))
    rom = Rom.read(source_rom())
    if args.match: inputs = [row for row in inputs if args.match in row[0]]
    if args.limit: inputs = inputs[:args.limit]
    assert inputs
    results, abi = [], set()
    with WorkEmulator(args.emulator, elf.with_suffix(".uze"), elf.parent / "emulator") as emu:
        emu.command(f"RUN_TO {symbols['main']//2}")
        emu.wait()
        emu.command("SD_RESET")
        emu.command(f"RUN_TO {symbols['call_ready']//2}")
        emu.wait()
        payload = (ROOT / "data/SpyVsSpy.dat").read_bytes()
        assert emu.memory("SPIRAM", 0, len(payload)) == payload
        guards = []
        for start, end in ((len(payload), 0x10000), (0x10800, 0x15000), (0x15824, 0x18000), (0x1b000,0x20000)):
            value = bytes((i*73+(i >> 9)+31) & 255 for i in range(start, end))
            write_memory(emu, "SPIRAM", start, value)
            guards.append((start, value))
        guard_start = 0x180
        internal_guard = bytes((i*29+53) & 255 for i in range(guard_start, 0x1000))
        write_memory(emu, "SRAM", guard_start, internal_guard)
        for index, (label, kind, actor, argument, before, video, pads, apu_seed) in enumerate(inputs):
            spec = functions[kind]
            after, expected_video, waits, samples, value, delays, io, work = reference(MPU, rom, spec, actor, argument, before, video, pads,
                extra_waits=getattr(args,'extra_waits',()),apu_seed=apu_seed)
            if index:
                emu.command(f"RUN_TO {symbols['call_run']//2}")
                emu.wait()
            write_memory(emu, "SPIRAM", 0x10000, before)
            write_memory(emu, "SPIRAM", 0x15000, video)
            write_memory(emu,"SRAM",symbols['action_apu_seed']&65535,bytes([apu_seed,0]))
            write_memory(emu,'SRAM',symbols['work_cycles']&65535,bytes(76))
            io_guard=bytes((i*29+17)&255 for i in range(256))
            write_memory(emu,"SPIRAM",0x1a400,io_guard)
            packet = struct.pack("<HBBBB", symbols[spec[1]]//2, actor, argument, 0, 0)+pads[:3]
            streams=len(pads)//3 if len(pads)>3 else 0
            write_memory(emu,"SRAM",symbols["call_stream_len"] & 65535,struct.pack("<H",streams))
            if streams: write_memory(emu,"SPIRAM",0x18000,pads)
            write_memory(emu, "SRAM", symbols["call_target"] & 65535, packet)
            if kind not in abi:
                emu.command(f"RUN_TO {symbols[spec[1]]//2}")
                emu.wait()
                old = emu.command("READ_REGS")
                emu.command("STEP_OUT")
                emu.wait()
                new = emu.command("READ_REGS")
                for register in (*range(2, 18), 28, 29):
                    assert old["regs"][register] == new["regs"][register], (label, "ABI", register)
                abi.add(kind)
            emu.command(f"RUN_TO {symbols['call_done']//2}")
            emu.wait()
            status = emu.memory("SRAM", symbols["call_status"] & 65535, 1)[0]
            assert status == 0, (label, "Native error", status)
            actual = emu.memory("SPIRAM", 0x10000, 2048)
            assert actual[:0x160]+actual[0x200:] == after[:0x160]+after[0x200:], (
                label, "CPU effects", [(hex(a), actual[a], after[a]) for a in range(2048)
                                       if not 0x160 <= a < 0x200 and actual[a] != after[a]][:16])
            count=emu.memory('SRAM',symbols['action_io_count']&65535,1)[0]
            assert count==len(io),(label,'I/O count',count,len(io))
            trace=emu.memory('SPIRAM',0x1a400,256)
            expected_io=bytes(b for event in io for b in event)
            assert trace[:count*4]==expected_io,(label,'Ordered source I/O',trace[:count*4].hex(),expected_io.hex())
            assert trace[count*4:]==io_guard[count*4:],(label,'I/O guard')
            observed_work = emu.memory('SRAM',symbols['work_cycles']&65535,76)
            assert observed_work == struct.pack('<III16I',*work[:3],*work[3]), (label,'Source work observations',
                struct.unpack('<III16I',observed_work),work)
            actual_video = emu.memory("SPIRAM", 0x15000, 2084)
            assert actual_video == expected_video, (label, "Video effects", [(hex(a), actual_video[a], expected_video[a])
                                        for a in range(2084) if actual_video[a] != expected_video[a]][:16])
            if value is not None:
                native_value = emu.memory("SRAM", symbols["call_value"] & 65535, 1)[0]
                assert native_value == value, (label, "Query value", native_value, value)
            assert struct.unpack("<HH", emu.memory("SRAM", symbols["call_waits"] & 65535, 4)) == (waits, samples), (label, "Wait/input boundaries")
            counters = emu.memory("SRAM", symbols["call_delays"] & 65535, 7)
            assert (*struct.unpack("<HH", counters[:4]),int.from_bytes(counters[4:],"little")) == delays, (label,"Fade busy-loop callbacks")
            internal = emu.memory("SRAM", guard_start, len(internal_guard))
            for address, (original, actual) in enumerate(zip(internal_guard, internal), guard_start):
                assert original == actual or 0xd1c <= address < 0xe1c or 0xe34 <= address < 0xed4, (label, "Renderer SRAM", hex(address))
            if streams:
                assert emu.memory("SPIRAM",0x18000,len(pads))==pads,(label,"Input stream changed")
            assert emu.command("READ_REGS")["regs"][1] == 0
            results.append({"name": label, "function": spec[1], "actor": actor, "video_waits": waits, "pad_samples": samples, "fade_short":delays[0],"fade_long":delays[1],"fade_source_cycles":delays[2],"source_io_events":len(io),"apu_status_input":apu_seed,"work_cycles":work[0],"work_instruction_callbacks":work[1],"work_digest":work[2],"work_pc_counts":work[3]})
            if index % 100 == 0 or index+1 == len(inputs):
                print(f"PASS: native {name} {index+1}/{len(inputs)} ({label})", flush=True)
        assert emu.memory("SPIRAM", 0, len(payload)) == payload
        for start, value in guards: assert emu.memory("SPIRAM", start, len(value)) == value, hex(start)
    assert hashes == {p: sha256((ROOT / p).read_bytes()).hexdigest() for p in hashes}
    report = {"passed": True, "rom_sha256": rom.digest, "sources": hashes, "scope": __doc__,
              "cases": len(inputs), "bytes_compared_per_case": 3972, "ordered_direct_device_io_compared": True,
              "work_scope":"Full native F11D instruction loops, literal cached original traces, no NMI; exact cycle/PC counts and rolling source-A/counter digest.", "device_scope":"Identical supplied APUSTATUS reads and ordered direct-command PPU/APU requests; graphics control writes are covered by CPU/video-state comparisons; no waveform, length-counter or NMI model.", "excluded_source_stack": "$0160..$01FF",
              "call_saved_abi_kinds_checked": sorted(abi), "renderer_sram_outside_working_set_preserved": True,
              "external_guard_bytes_verified_including_assets": len(payload)+sum(len(v) for _,v in guards),
              "fixture_elf_sha256": sha256(elf.read_bytes()).hexdigest(), "extra_flags":list(extra_flags),
              "extra_source_wait_pcs":list(getattr(args,'extra_waits',())),
              "vectors_sha256": sha256(b"".join(label.encode()+b"\0"+bytes([kind,actor,argument])+before+video+pads+bytes([apu_seed])
                                                for label,kind,actor,argument,before,video,pads,apu_seed in inputs)).hexdigest(), "results": results}
    write_if_changed(elf.parent / ("quick-report.json" if args.limit or args.match else "report.json"), json.dumps(report, indent=2)+"\n")
