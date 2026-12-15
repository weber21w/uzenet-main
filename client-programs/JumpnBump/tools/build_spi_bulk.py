"""Project-only bulk SPI padding changes; leave the shared kernel untouched."""
from pathlib import Path
import re,sys

source=Path(sys.argv[1]).read_text()
def code(s):return ''.join(re.sub(r';[^\n]*','',s).split())
def replace(label,expected,replacement):
    global source
    start=source.index(label+':\n');end=source.index('/*',start)
    assert code(source[start:end])==code(expected),'Shared '+label+' changed; review overlay'
    if replacement is not None:source=source[:start]+replacement+'\n\n\n'+source[end:]

replace('SpiRamReadInto','''SpiRamReadInto:
 cbi SR_PORT,SR_PIN
 ldi r25,0x03
 out SR_DR,r25
 call spiram_address
 ldi r25,4
 dec r25
 brne .-4
 ldi r25,0xFF
 out SR_DR,r25
 movw XL,r20
 nop
 rjmp .
spiramri_loop:
 subi r18,1
 sbci r19,0
 breq spiramri_endl
 ldi r24,3
 dec r24
 brne .-4
 in r24,SR_DR
 out SR_DR,r25
 st X+,r24
 rjmp spiramri_loop
spiramri_endl:
 lpm r24,Z
 lpm r24,Z
 rjmp .
 in r24,SR_DR
 st X+,r24
 sbi SR_PORT,SR_PIN
 ret
''',None)
replace('SpiRamWriteFrom','''SpiRamWriteFrom:
 cbi SR_PORT,SR_PIN
 ldi r25,0x02
 out SR_DR,r25
 call spiram_address
 movw XL,r20
spiramwf_loop:
 ldi r25,3
 dec r25
 brne .-4
 nop
 ld r25,X+
 out SR_DR,r25
 subi r18,1
 sbci r19,0
 nop
 brne spiramwf_loop
 ldi r25,4
 dec r25
 brne .-4
 sbi SR_PORT,SR_PIN
 ret
''','''SpiRamWriteFrom:
 cbi SR_PORT,SR_PIN
 ldi r25,0x02
 out SR_DR,r25
 call spiram_address
 movw XL,r20
spiramwf_loop:
 ldi r25,3
 dec r25
 brne .-4
 /* Retain the project's 17-clock hardware minimum between writes. */
 ld r25,X+
 out SR_DR,r25
 subi r18,1
 sbci r19,0
 nop
 brne spiramwf_loop
 /* Keep the full 17-clock final transfer hold before CS rises. */
 ldi r25,4
 dec r25
 brne .-4
 sbi SR_PORT,SR_PIN
 ret
''')
source+='\n.global JnbFastSpiBulk\n.set JnbFastSpiBulk,1\n'
Path(sys.argv[2]).write_text(source)
