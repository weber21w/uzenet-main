#!/usr/bin/env python3
"""Compile gameplay/AI/world and NMI to dense, statically bound native AVR.

Each operation calls a statically selected AVR helper with inline constant
operands/source-address metadata. Branches/calls use native labels. No source
opcode fetch, bytecode dispatcher, emulated program counter or code overlay.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import sys
from disassemble import decode
from generate_timed_players import ENTRIES as PLAYERS
from generate_timed_services import ENTRIES as SERVICES,TABLES as SERVICE_TABLES
from generate_timed_actions import ACTION_ENTRIES,SLOTS
from rom import ROOT,Rom,source_rom,write_if_changed

WORLD_ENTRIES={0x9a43:'gameplay_loop',0x9a52:'gameplay_work',0x84f3:'game_init',0x9a29:'player_modes',
    0xf212:'ai_both',0xf21d:'ai_actor',0xfae8:'ai_objectives',0x9b39:'world_stage',
    0x9b0c:'movement_stage',0x9b19:'transition_stage',0x9b25:'mechanism_stage',0x9b32:'object_stage'}
from check_ai import FUNCTIONS as AI_FUNCTIONS
AI_ENTRIES={pc:name.removeprefix('spy_') for pc,name,*_ in AI_FUNCTIONS}
ENTRIES={**SERVICES,**PLAYERS,**ACTION_ENTRIES,**WORLD_ENTRIES,**AI_ENTRIES}
TABLES={0x8daa:(0x8dae,4),**SERVICE_TABLES,0xc9ef:(0xc9f3,4),0xccae:(0xccb5,4),
        0xd196:(0xd1b1,8),0xf277:(0xf27b,14),0xf2c2:(0xf2c6,10)}


def targets(rom,pc):
    start,count=TABLES[pc]
    values=[int.from_bytes(rom.prg[p-0x8000:p-0x8000+2],'little') for p in range(start,start+count*2,2)]
    if pc==0xc9ef:
        # Reviewed source direction FF wraps ASL to FE and aliases CAF1/CAF2.
        alias=int.from_bytes(rom.prg[0x4af1:0x4af3],'little');assert alias==0xcb16
        values.append(alias)
    return values


def graph(rom):
    todo=[*ENTRIES,0x8066];seen={}
    while todo:
        pc=todo.pop()
        if pc in seen:continue
        row=decode(rom.prg,pc);assert row,hex(pc)
        name,mode,raw,operand,target=row;seen[pc]=row
        assert name!='BRK',hex(pc)
        if name in ('RTS','RTI'):continue
        if name=='JMP':todo.extend(targets(rom,pc) if mode=='j' else [target])
        elif name=='JSR' or mode=='r':todo.extend((target,pc+len(raw)))
        else:todo.append(pc+len(raw))
    for caller,(target,escape) in SLOTS.items():
        assert seen[caller][0]=='JSR' and seen[caller][4]==target
        assert [pc for pc,row in seen.items() if row[0] in ('JSR','JMP') and row[1]!='j' and row[4]==target]==[caller]
        assert rom.prg[escape-0x8000:escape-0x8000+3]==b'\x68\x68\x60'
    return seen


def generate(MPU):
    from dense_mode13_codegen import emit
    rom=Rom.read(source_rom())
    return emit(rom,graph(rom),ENTRIES,TABLES,targets,SLOTS,MPU,Path(__file__))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--py65-path');a=p.parse_args()
    if a.py65_path:sys.path.insert(0,str(Path(a.py65_path).resolve()))
    from py65.devices.mpu6502 import MPU
    generate(MPU)
