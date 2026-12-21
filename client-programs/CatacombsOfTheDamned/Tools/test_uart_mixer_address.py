"""Execute the kernel UART2 pointer calculation on the AVR simulator.

Checks all 256 audio r1 values and 16 ring offsets, including a page crossing.
The historical implementation must fail the same fixture. Requires avr-gdb.
"""
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
kernel = ROOT.parents[1] / 'kernel'
old = '''ldi ZL,lo8(uart_tx_buf)
ldi ZH,hi8(uart_tx_buf)
lds r18,uart_tx_tail
add ZL,r18
adc ZH,r1'''


def check(code, folder, name):
    source = '''#define ZL r30
#define ZH r31
.section .text
.global __vectors
__vectors:
    clr r20
    clr r21
again:
    mov r1,r20
    sts uart_tx_tail,r21
''' + code + '''
    ldi r24,lo8(uart_tx_buf)
    ldi r25,hi8(uart_tx_buf)
    add r24,r21
    brcc no_carry
    inc r25
no_carry:
    cp r30,r24
    cpc r31,r25
    brne failed
    inc r21
    cpi r21,16
    brne again
    clr r21
    inc r20
    brne again
    ldi r24,1
    rjmp finish
failed:
    ldi r24,0
finish:
    sts result,r24
.global done
done:
    rjmp done
.section .bss
    .space 248
uart_tx_buf: .space 16
uart_tx_tail: .space 1
.global result
result: .space 1
'''
    asm, elf = folder / (name + '.S'), folder / (name + '.elf')
    asm.write_text(source)
    subprocess.run(['avr-gcc', '-mmcu=atmega644', '-nostdlib', str(asm), '-o', str(elf)], check=True)
    output = subprocess.check_output(['avr-gdb', '-q', '-batch', str(elf),
        '-ex', 'target sim', '-ex', 'load', '-ex', 'break done', '-ex', 'run',
        '-ex', 'printf "UART_RESULT=%d\\n", *(unsigned char *)&result'],
        text=True, stderr=subprocess.STDOUT, timeout=30)
    match = re.search(r'UART_RESULT=(\d+)', output)
    assert match, output
    return int(match[1])


with tempfile.TemporaryDirectory(prefix='catacombs-uart-') as directory:
    folder = Path(directory)
    assert check(old, folder, 'old') == 0, 'Fixture must detect the old bug'
    for filename in ('soundMixerInline.s', 'soundMixerVsync.s'):
        text = (kernel / filename).read_text().split('uart2_tx_check:', 1)[1]
        code = text.split('lds   r0,', 1)[0]
        lines = [line.split(';')[0].strip() for line in code.splitlines()]
        lines = [line for line in lines if line]
        assert sum(2 if line.startswith('lds ') else 1 for line in lines) == 6
        assert check('\n'.join(lines), folder, filename) == 1, filename
        print(f'PASS {filename}: 4096 register/offset combinations; six cycles')
    print('PASS historical sequence rejected')
