import subprocess
import sys

rows = subprocess.check_output(['avr-size', sys.argv[1]], text=True).splitlines()
text, data, bss = map(int, rows[1].split()[:3])
assert text + data <= 61440, 'ROM overlaps bootloader'
assert data + bss <= 3712, 'Less than 384 bytes remain for stack'
print(f'Flash {text+data}/61440; static SRAM {data+bss}/4096; stack reserve {4096-data-bss}')
