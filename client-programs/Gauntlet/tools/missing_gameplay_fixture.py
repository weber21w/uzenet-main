"""Build an isolated call-test image; never relax the production BL5 limit.

This fixture has no resident bootloader and cannot load assets. Calls patches
LoadWorld to RET before starting it. Production packages still require 60 KiB.
"""
from pathlib import Path
import subprocess,struct,zlib
ROOT=Path(__file__).resolve().parents[1]
AVR=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin')
def build():
    folder=ROOT/'build/missing-gameplay/call-firmware';folder.mkdir(exist_ok=True)
    subprocess.run([str(AVR/'avr-objcopy'),'-O','binary','-R','.eeprom',str(ROOT/'default/Gauntlet.elf'),str(folder/'Gauntlet.bin')],check=True)
    (folder/'Gauntlet.sym').write_bytes(subprocess.check_output([str(AVR/'avr-nm'),'-n',str(ROOT/'default/Gauntlet.elf')]))
    data=(folder/'Gauntlet.bin').read_bytes();assert len(data)<=65536
    header=bytearray((ROOT/'build/missing-gameplay/before/GAUNT128.UZE').read_bytes()[:512])
    struct.pack_into('<I',header,8,len(data));struct.pack_into('<I',header,334,zlib.crc32(data))
    (folder/'GAUNT128.UZE').write_bytes(header+data)
    return folder
if __name__=='__main__':print(build())
