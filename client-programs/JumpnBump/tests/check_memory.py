"""Fail before packing a ROM that overlaps the bootloader or crowds the stack."""
import subprocess, sys
from pathlib import Path
elf = Path(sys.argv[1])
text, data, bss = map(int, subprocess.check_output(
    ['avr-size', str(elf)], text=True).splitlines()[-1].split()[:3])
assert text + data <= 61440, f'Bootloader limit exceeded: {text + data}/61440'
names = {a[2]: int(a[0], 16) & 65535 for line in subprocess.check_output(
    ['avr-nm', str(elf)], text=True).splitlines() if len(a := line.split()) == 3}
top = 4096  # audio builds keep the 256-byte sample ring above the stack
if names.get('jnb_audio_ring', 0) >= 0x1000:
    assert names['jnb_audio_ring'] == 0x1000 and names['__stack'] == 0xfff, 'Sample ring/stack layout changed'
    top -= 256
assert top - data - bss >= 220, f'Insufficient stack reserve: {top-data-bss}'
print(f'PASS memory: {text+data}/61440 application bytes, {top-data-bss} SRAM bytes reserved for stack')

# The compact exact-row cache stores 12-bit, eight-byte row addresses.
symbols={a[2]:int(a[0],16) for line in subprocess.check_output(['avr-nm',str(elf)],text=True).splitlines() if len(a:=line.split())==3}
if 'JnbAudioFill' in symbols:
    base=symbols['jnb_exact_row_pixels']
    tiles=symbols['rcproam_vm_ram_tiles']&65535
    assert base%8==0 and tiles%8==0, 'Compact edge rows require eight-byte alignment'
    sizes={a[3]:int(a[1],16) for line in subprocess.check_output(['avr-nm','-S',str(elf)],text=True).splitlines() if len(a:=line.split())==4}
    assert base+sizes['jnb_exact_row_pixels']<=32768 and tiles+2304<=32768, 'Compact edge address exceeds 12-bit row range'
    if 'net_rows' in symbols:
        assert symbols['net_rows']%8==0 and symbols['net_rows']+sizes['net_rows']<=32768, 'Status font rows exceed compact edge alignment/range'
    print('PASS compact edge-cache address range and row alignment')
if symbols.get('M18AlignedMaterialPalettes'):
    import tempfile
    assert symbols['jnb_m18_material_palettes_flash']%16==0, 'Material palette must align to 16'
    sizes={a[3]:int(a[1],16) for line in subprocess.check_output(['avr-nm','-S',str(elf)],text=True).splitlines() if len(a:=line.split())==4}
    assert sizes['jnb_m18_material_palettes_flash']==64, 'Expected four 16-entry palettes'
    with tempfile.TemporaryDirectory(prefix='jnb-palette-check-') as temporary:
        binary=Path(temporary)/'flash.bin'
        subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',str(elf),str(binary)],check=True)
        flash=binary.read_bytes()
    name='jnb_m18_player_pixels'
    ids=flash[symbols[name]:symbols[name]+sizes[name]]
    if symbols.get('M18PackedSourceRows'):
        assert len(ids)==1152
        ids=bytes(n for v in ids for n in (v&15,v>>4))
    assert len(ids)==sizes[name]*(2 if symbols.get('M18PackedSourceRows') else 1) and all(v<16 for v in ids), f'Non-nibble material in {name}'
    print('PASS aligned palette and linked material-ID range')
if symbols.get('M18ByteStepRamRows'):
    assert symbols['rcproam_vm_ram_tiles']%8==0, 'Byte-step material rows require eight-byte-aligned RAM tiles'
    print('PASS byte-step RAM-row alignment')
