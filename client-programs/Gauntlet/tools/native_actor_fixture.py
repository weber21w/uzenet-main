"""Build valid native object indices for synthetic emulator fixtures.

The game uses the captured NES chains directly. Tests that replace actor
records must replace the associated chains and cooldowns as well.
"""
import struct


def write_spi(api, address, data):
    for i in range(0, len(data), 128):
        api.command(f'WRITE_MEM SPIRAM {address+i} ' + ' '.join(map(str, data[i:i+128])))


def rebuild_actor_index(api, offsets):
    actors = api.memory('SPIRAM', offsets['LEVEL_ACTORS'], 1024)
    kinds = api.memory('SPIRAM', offsets['LEVEL_OBJECT_KIND'], 128)
    ram = bytearray(api.memory('SPIRAM', offsets['LEVEL_NES_RAM'], 2048))
    ram[0x100:0x120] = bytes([128])*32
    ram[0x380:0x400] = bytes([128])*128
    ram[0x400:0x480] = kinds
    ram[0x600:0x680] = bytes(128)
    free = []
    for slot in range(2, 128):
        x, y, kind, direction, hp, flags, cooldown = struct.unpack_from('<6BH', actors, slot*8)
        if kind:
            assert cooldown <= 255, ('fixture cooldown must be a saturating byte', slot, cooldown)
            ram[0x400+slot] = kind
            ram[0x480+slot], ram[0x500+slot] = x*4, y*4
            ram[0x600+slot] = cooldown
        if ram[0x400+slot]:
            column = ram[0x480+slot] >> 3
            ram[0x380+slot] = ram[0x100+column]
            ram[0x100+column] = slot
        else:
            free.append(slot)
    for slot, successor in zip(free, free[1:]+[128]):
        ram[0x380+slot] = successor
    ram[0x65] = free[0] if free else 128
    ram[0x6e] = ram[0x6f] = ram[0x86] = ram[0x87] = 0
    write_spi(api, offsets['LEVEL_NES_RAM'], ram)


def insert_door(api, offsets, x_half, y_half):
    """Allocate a temporary door through the free stack, never a live slot."""
    ram = bytearray(api.memory('SPIRAM', offsets['LEVEL_NES_RAM'], 2048))
    slot = ram[0x65]
    assert 2 <= slot < 128, 'No free object slot for the door fixture'
    ram[0x65] = ram[0x380+slot]
    column = x_half >> 3
    ram[0x380+slot] = ram[0x100+column]
    ram[0x100+column] = slot
    ram[0x400+slot], ram[0x480+slot], ram[0x500+slot] = 14, x_half, y_half
    ram[0x600+slot] = 0
    write_spi(api, offsets['LEVEL_NES_RAM'], ram)
    write_spi(api, offsets['LEVEL_OBJECT_KIND']+slot, bytes([14]))
    return slot
