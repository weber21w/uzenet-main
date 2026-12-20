#!/usr/bin/env python3
"""Conservative 6502 CFG recovery, complete byte coverage, ca65 round trip.

Only reachable official instructions become code. Computed jumps and bytes not
reachable from known entries remain unresolved, never silently guessed as code.
Add measured entry points to analysis/entries.json as captures become available.
"""
import argparse
import json
from collections import deque
from hashlib import sha256
from rom import ROOT, Rom, source_rom, write_if_changed

# Official NMOS 6502 instructions. Dots are unsupported/unofficial opcodes.
ROWS = """
BRK.i ORA.ix . . . ORA.z ASL.z . PHP.i ORA.n ASL.a . . ORA.w ASL.w .
BPL.r ORA.iy . . . ORA.zx ASL.zx . CLC.i ORA.wy . . . ORA.wx ASL.wx .
JSR.w AND.ix . . BIT.z AND.z ROL.z . PLP.i AND.n ROL.a . BIT.w AND.w ROL.w .
BMI.r AND.iy . . . AND.zx ROL.zx . SEC.i AND.wy . . . AND.wx ROL.wx .
RTI.i EOR.ix . . . EOR.z LSR.z . PHA.i EOR.n LSR.a . JMP.w EOR.w LSR.w .
BVC.r EOR.iy . . . EOR.zx LSR.zx . CLI.i EOR.wy . . . EOR.wx LSR.wx .
RTS.i ADC.ix . . . ADC.z ROR.z . PLA.i ADC.n ROR.a . JMP.j ADC.w ROR.w .
BVS.r ADC.iy . . . ADC.zx ROR.zx . SEI.i ADC.wy . . . ADC.wx ROR.wx .
. STA.ix . . STY.z STA.z STX.z . DEY.i . TXA.i . STY.w STA.w STX.w .
BCC.r STA.iy . . STY.zx STA.zx STX.zy . TYA.i STA.wy TXS.i . . STA.wx . .
LDY.n LDA.ix LDX.n . LDY.z LDA.z LDX.z . TAY.i LDA.n TAX.i . LDY.w LDA.w LDX.w .
BCS.r LDA.iy . . LDY.zx LDA.zx LDX.zy . CLV.i LDA.wy TSX.i . LDY.wx LDA.wx LDX.wy .
CPY.n CMP.ix . . CPY.z CMP.z DEC.z . INY.i CMP.n DEX.i . CPY.w CMP.w DEC.w .
BNE.r CMP.iy . . . CMP.zx DEC.zx . CLD.i CMP.wy . . . CMP.wx DEC.wx .
CPX.n SBC.ix . . CPX.z SBC.z INC.z . INX.i SBC.n NOP.i . CPX.w SBC.w INC.w .
BEQ.r SBC.iy . . . SBC.zx INC.zx . SED.i SBC.wy . . . SBC.wx INC.wx .
""".split()
assert len(ROWS) == 256
OPS = {op: tuple(text.split(".")) for op, text in enumerate(ROWS) if text != "."}
assert len(OPS) == 151
LENGTH = {"i": 1, "a": 1, "n": 2, "z": 2, "zx": 2, "zy": 2,
          "ix": 2, "iy": 2, "r": 2, "w": 3, "wx": 3, "wy": 3, "j": 3}
IO = {0x2000: "PPUCTRL", 0x2001: "PPUMASK", 0x2002: "PPUSTATUS",
      0x2003: "OAMADDR", 0x2004: "OAMDATA", 0x2005: "PPUSCROLL",
      0x2006: "PPUADDR", 0x2007: "PPUDATA", 0x4010: "DMC_CONTROL",
      0x4014: "OAMDMA", 0x4015: "APUSTATUS", 0x4016: "JOY1", 0x4017: "JOY2_FRAME"}


def decode(prg, pc):
    off = pc - 0x8000
    if not 0 <= off < 32762 or prg[off] not in OPS:
        return None
    name, mode = OPS[prg[off]]
    size = LENGTH[mode]
    if off + size > 32762:
        return None
    raw = prg[off:off + size]
    operand = int.from_bytes(raw[1:], "little")
    target = (pc + 2 + (operand if operand < 128 else operand - 256)) & 65535 if mode == "r" else operand
    return name, mode, raw, operand, target


def recover(prg, entries):
    todo = deque(sorted(entries))
    code, owner, edges, unresolved = {}, {}, [], []
    while todo:
        pc = todo.popleft()
        if pc in code:
            continue
        if not 0x8000 <= pc < 0xfffa:
            unresolved.append({"pc": pc, "reason": "control transfer outside PRG code region"})
            continue
        item = decode(prg, pc)
        if not item:
            unresolved.append({"pc": pc, "reason": "unofficial opcode or truncated instruction"})
            continue
        name, mode, raw, operand, target = item
        if any(a in owner for a in range(pc, pc + len(raw))):
            raise ValueError(f"Conflicting instruction boundaries at ${pc:04X}; review entry evidence")
        code[pc] = item
        owner.update({a: pc for a in range(pc, pc + len(raw))})
        next_pc = pc + len(raw)
        if mode == "r" or name in ("JSR", "JMP"):
            kind = "branch" if mode == "r" else name.lower()
            edges.append({"from": pc, "to": target, "kind": kind, "indirect": mode == "j"})
            if mode == "j":
                unresolved.append({"pc": pc, "pointer": operand, "reason": "computed JMP needs trace/table analysis"})
            else:
                todo.append(target)
        if name not in ("RTS", "RTI", "JMP", "BRK"):
            todo.append(next_pc)
        elif name == "BRK":
            unresolved.append({"pc": pc, "reason": "BRK: inspect interrupt/inline-data semantics"})
    return code, owner, edges, unresolved


def instruction(pc, item):
    name, mode, raw, value, target = item
    byte = f"${value:02X}"
    word = IO.get(value, f"${value:04X}")
    # Force absolute addressing even for operands below $0100.
    absword = f"a:{word}"
    operands = {"i": "", "a": "a", "n": f"#{byte}", "z": byte,
                "zx": byte + ",x", "zy": byte + ",y", "ix": f"({byte},x)",
                "iy": f"({byte}),y", "w": absword, "wx": absword + ",x",
                "wy": absword + ",y", "j": f"(${value:04X})", "r": f"L{target:04X}"}
    return f"{name.lower():4s} {operands[mode]}".rstrip()


def reviewed_regions(prg, owner, occupied, regions):
    result = {}
    for region in regions:
        start, end = int(region["start"], 16), int(region["end_exclusive"], 16)
        if not 0x8000 <= start < end <= 0xfffa:
            raise ValueError("Reviewed data region outside PRG data range")
        if not region.get("evidence") or not region.get("name"):
            raise ValueError("Reviewed data needs evidence and a name")
        span = set(range(start, end))
        if span.intersection(owner) or span.intersection(occupied):
            raise ValueError("Reviewed data region overlaps code/table/another region")
        if sha256(prg[start-0x8000:end-0x8000]).hexdigest() != region["sha256"]:
            raise ValueError("Reviewed data region bytes changed")
        occupied.update(span)
        result[start] = region
    return result


def generate(rom, extra, tables=None, regions=None):
    tables = tables or []
    entries = set(rom.vectors.values()) | {int(e["address"], 16) for e in extra}
    table_report = []
    for table in tables:
        address = int(table["table"], 16)
        dispatch = int(table["dispatch"], 16)
        if rom.prg[dispatch - 0x8000:dispatch - 0x8000 + 3] != b"\x6c\x5e\x00":
            raise ValueError("Reviewed dispatch changed")
        values = [int.from_bytes(rom.prg[address - 0x8000 + i * 2:address - 0x8000 + i * 2 + 2], "little")
                  for i in range(table["count"])]
        if not all(0x8000 <= value < 0xfffa for value in values):
            raise ValueError("Reviewed jump table points outside PRG")
        entries.update(values)
        table_report.append(dict(table, targets=values))
    code, owner, edges, unresolved = recover(rom.prg, entries)
    data_bytes = set()
    table_at = {}
    for table in table_report:
        address = int(table["table"], 16)
        span = set(range(address, address + 2 * table["count"]))
        if span.intersection(owner) or span.intersection(data_bytes):
            raise ValueError("Reviewed jump table overlaps code/another table")
        data_bytes.update(span)
        table_at[address] = table
    table_byte_count = len(data_bytes)
    data_at = reviewed_regions(rom.prg, owner, data_bytes, regions or [])
    for table in table_report:
        dispatch = int(table["dispatch"], 16)
        if dispatch not in code:
            raise ValueError("Reviewed dispatcher is not reachable")
        for target in table["targets"]:
            edges.append({"from": dispatch, "to": target, "kind": "reviewed_table", "indirect": False})
    reviewed = {int(t["dispatch"], 16) for t in tables}
    unresolved = [item for item in unresolved if item["pc"] not in reviewed]
    lines = ['; Generated by tools/disassemble.py; do not hand edit.',
             '; Reachability is evidence of code, not proof of semantic understanding.',
             '; UNRESOLVED bytes may be data, tables, or untraced code.',
             '.setcpu "6502"', '.segment "PRG"', '.org $8000']
    lines += [f"{name} = ${addr:04X}" for addr, name in IO.items()]
    refs = []
    symbols = json.loads((ROOT / "analysis/symbols.json").read_text())
    pc = 0x8000
    while pc < 0xfffa:
        if f"{pc:04X}" in symbols:
            lines.append("; " + symbols[f"{pc:04X}"])
        if pc in code:
            item = code[pc]
            name, mode, raw, value, target = item
            lines.append(f"L{pc:04X}:  {instruction(pc, item):26s} ; {pc:04X}: {raw.hex(' ').upper()}")
            if mode in ("w", "wx", "wy") and 0x2000 <= value <= 0x4017:
                refs.append({"pc": pc, "opcode": name, "address": value,
                             "register": IO.get(value, "PPU_MIRROR" if value < 0x4000 else "APU_REGISTER")})
            pc += len(raw)
        elif pc in table_at:
            table = table_at[pc]
            lines.append(f"T{pc:04X}:  .word " + ",".join(f"${v:04X}" for v in table["targets"]) + " ; REVIEWED DISPATCH TABLE")
            pc += 2 * table["count"]
        elif pc in data_at:
            region = data_at[pc]
            end = int(region["end_exclusive"], 16)
            lines.append("; REVIEWED DATA: " + region["evidence"])
            lines.append(f"D{pc:04X}:")
            while pc < end:
                limit = min(pc+8, end)
                raw = rom.prg[pc-0x8000:limit-0x8000]
                lines.append(f"        .byte {','.join(f'${b:02X}' for b in raw):39s} ; {pc:04X} DATA {region['name']}")
                pc = limit
        else:
            end = min(pc + 8, 0xfffa)
            while any(a in code or a in table_at or a in data_at for a in range(pc + 1, end)):
                end -= 1
            raw = rom.prg[pc - 0x8000:end - 0x8000]
            lines.append(f"        .byte {','.join(f'${b:02X}' for b in raw):39s} ; {pc:04X} UNRESOLVED")
            pc = end
    lines += ['vectors:', '        .word ' + ','.join(f"${a:04X}" for a in rom.vectors.values()), '']
    out = ROOT / "data/analysis"
    write_if_changed(out / "prg.asm", "\n".join(lines))
    report = {"rom_sha256": rom.digest, "vectors": rom.vectors,
              "instruction_count": len(code), "reachable_code_bytes": len(owner),
              "unresolved_bytes": 32762 - len(owner) - len(data_bytes), "vector_bytes": 6,
              "reviewed_table_bytes": table_byte_count,
              "reviewed_data_bytes": len(data_bytes)-table_byte_count,
              "reviewed_data_regions": regions or [],
              "code_coverage_percent": round(len(owner) * 100 / 32768, 2),
              "entry_evidence": extra, "reviewed_jump_tables": table_report,
              "unresolved_control_flow": unresolved,
              "edges": edges, "hardware_references": refs}
    write_if_changed(out / "coverage.json", json.dumps(report, indent=2) + "\n")
    return report


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--rom", type=str)
    args = p.parse_args()
    rom = Rom.read(args.rom or source_rom())
    extra = json.loads((ROOT / "analysis/entries.json").read_text())
    tables = json.loads((ROOT / "analysis/jump_tables.json").read_text())
    regions = json.loads((ROOT / "analysis/data_regions.json").read_text())
    report = generate(rom, extra, tables, regions)
    print(f"{report['instruction_count']} instructions / {report['reachable_code_bytes']} reachable bytes; "
          f"{report['reviewed_table_bytes']} dispatch / {report['reviewed_data_bytes']} reviewed data bytes; "
          f"{report['unresolved_bytes']} unresolved bytes; 6 vector bytes")
