"""Inspect a captured CPU mapping; py65 can be installed in build/python."""
from pathlib import Path
import sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
from py65.disassembler import Disassembler
mem=list((ROOT/'build/monsters/mapped.cpu').read_bytes())
dis=Disassembler(MPU(memory=mem))
pc=int(sys.argv[1],16);end=int(sys.argv[2],16)
while pc<end:
    length,text=dis.instruction_at(pc)
    print(f'{pc:04X}: {bytes(mem[pc:pc+length]).hex(" "):9s} {text}')
    pc+=length
