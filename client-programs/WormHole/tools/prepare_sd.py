#!/usr/bin/env python3
"""Complete the checkout's SD driver in a generated demo-local copy."""
from pathlib import Path
import re
import sys

source = Path(sys.argv[1]).read_text()
# At 28.636 MHz, SPI2X plus /64 is too fast for card initialization.
# Explicit /128 without SPI2X gives about 224 kHz; restore /2 afterwards.
source, slow = re.subn(r'#define\s+FCLK_SLOW\(\)[^\n]+',
    '#define FCLK_SLOW() do { SPCR=0x53; SPSR=0; } while(0)', source)
source, fast = re.subn(r'#define\s+FCLK_FAST\(\)[^\n]+',
    '#define FCLK_FAST() do { SPCR=0x50; SPSR=1; } while(0)', source)
if slow != 1 or fast != 1:
    raise SystemExit('Unsupported SD driver: cannot locate SPI clock hooks')
# Fix the stock shutdown mask's operator precedence.
source = source.replace('~(1<<PB7)+(1<<PB5)', '~((1<<PB7)|(1<<PB5))')
if not re.search(r'void\s+disk_timerproc\s*\([^;]*\)\s*\{', source):
    source += '\nvoid disk_timerproc(void){if(Timer1) --Timer1; if(Timer2) --Timer2;}\n'
Path(sys.argv[2]).write_text(source)
