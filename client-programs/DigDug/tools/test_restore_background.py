from pathlib import Path
from avr_cycle_sim import Cpu,Program
root=Path(__file__).resolve().parents[1]
program=Program(root/'kernel_local/restore.s',{'free_tile_index':0x50,'ram_tiles_restore':0x300})
for count in range(55):
    cpu=Cpu(program)
    cpu.sram[0x50]=count
    cpu.sram[0x900:0xc0c]=bytes([85])*780
    expected=bytearray([85])*780
    for n in range(count):
        address=0x900+n*11
        cpu.sram[0x300+n*3:0x303+n*3]=bytes([address&255,address>>8,128+n])
        expected[n*11]=128+n
    for r in [*range(2,18),28,29]: cpu.r[r]=r+33
    cycles=cpu.run('RestoreBackground')
    assert cpu.sram[0x900:0xc0c]==expected
    assert all(cpu.r[r]==r+33 for r in [*range(2,18),28,29])
    assert cpu.r[1]==0
    assert cycles==9+11*count
print('AVR restoration: PASS (0..54 records, precise VRAM writes, ABI, 9+11N cycles)')
