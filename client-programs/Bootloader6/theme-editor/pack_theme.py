"""Use packrom dependency= to append two theme sectors at file offset 0xF200."""
from pathlib import Path
import struct
import subprocess
import zlib

for line in subprocess.check_output(['avr-size', '-A', 'build/editor.elf'], text=True).splitlines():
    fields = line.split()
    if fields and fields[0] == '.data':
        assert int(fields[1]) == 0, 'application startup requires all constants in PROGMEM'
    if fields and fields[0] == '.bss':
        assert int(fields[1]) <= 3600, 'reserve 464 bytes for application/ISR stack; reload reuses undo storage'
program = Path('build/editor.bin').read_bytes()
assert 2 <= len(program) <= 61440
theme = Path('../assets/UZENET.FNT').read_bytes()
assert len(theme) == 1024
icon = bytearray()
packed_icon = bytearray()
for y in range(16):
    for x in range(16):
        color = 0xFF if x in (0,15) or y in (0,15) else ((x//2) | ((y//2)<<3) | 0x40)
        packed_icon.append(color)
        icon.extend(((color & 7) << 5, (color & 0x38) << 2, color & 0xC0))
Path('build/theme-icon.raw').write_bytes(icon)
Path('build/gameinfo.properties').write_text(
    'name=BL6 Theme Editor\n'
    'author=Uzenet\n'
    'year=2026\n'
    'description=Live BL6 fonts, colors and scanlines. Saves its own theme to SD.\n'
    'icon=build/theme-icon.raw\n'
    'sd=fast\n'
    'dependency=../assets/UZENET.FNT\n')
subprocess.run(['build/packrom', '--full-width-text', 'build/editor.hex', 'build/UZENET.UZE',
                'build/gameinfo.properties'], check=True)
data = Path('build/UZENET.UZE').read_bytes()
assert len(data) == 0xF600
assert data[:8] == b'UZEBOX\x01\x00'
assert struct.unpack_from('<I', data, 8)[0] == len(program)
assert struct.unpack_from('<I', data, 0x14E)[0] == zlib.crc32(program)
assert struct.unpack_from('<I', data, 0x195)[0] == len(theme)
assert data[78:334] == packed_icon and data[0x19A] == 3
assert data[512:0xF200] == program.ljust(61440, b'\xff')
assert data[0xF200:] == theme
print(f'UZENET.UZE: {len(program)} executable bytes, 1024 mutable theme bytes at 0xF200')
