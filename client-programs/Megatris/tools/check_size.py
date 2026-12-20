import subprocess
import sys

row = subprocess.check_output(['avr-size', sys.argv[1]], text=True).splitlines()[1]
text, data, bss = map(int, row.split()[:3])
assert text + data <= 61440, 'ROM overlaps bootloader'
assert data + bss <= 3712, 'Less than 384 bytes remain for stack'
print(f'Flash {text+data}/61440; static SRAM {data+bss}/4096; stack reserve {4096-data-bss}')
