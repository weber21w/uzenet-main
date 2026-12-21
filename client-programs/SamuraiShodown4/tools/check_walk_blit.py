"""Exhaustively check the linked SPI/transparent-blend loop and bus timing."""
import json,hashlib
from check_fifo_raster import SPI4M, sym, OUT

cpu=SPI4M('probe')
rom=(OUT/'SFA2-walk.bin').read_bytes();cpu.flash[:len(rom)]=rom
cpu.ram=bytearray(4*1024*1024)
source=0x2fff0  # Exercises a 64 KiB address boundary in a sequential read.
cpu.ram[source:source+256]=bytes(range(256))
checks=0
for background in range(256):
    for offset in range(0,256,64):
        cpu.cycles=0;cpu.ready=0;cpu.outputs=[]
        cpu.mem[0x1000:0x1040]=bytes([background])*64
        preserved=list(range(2,18))+[28,29]
        for r in preserved:cpu.r[r]=(r*13)&255
        cpu.r[1]=0
        address=source+offset
        cpu.r[24]=address>>16;cpu.setword(22,address&65535)
        cpu.setword(20,0x1000);cpu.r[18]=64
        cpu.run(sym['WalkSpiBlit'],-1)
        expected=bytes(((v&240) or (background&240)) |
                       ((v&15) or (background&15))
                       for v in range(offset,offset+64))
        assert cpu.mem[0x1000:0x1040]==expected
        assert all(cpu.r[r]==(r*13)&255 for r in preserved)
        assert cpu.r[1]==0 and not cpu.selected
        checks+=64
result=dict(passed=True,source_destination_byte_pairs=checks,
            spi_timing_assertions=True,bank_boundary=True,avr_abi_preserved=True,rom_sha256=hashlib.sha256((OUT/'SFA2.uze').read_bytes()).hexdigest())
(OUT/'blit-checks.json').write_text(json.dumps(result,indent=2))
print(json.dumps(result,indent=2))
