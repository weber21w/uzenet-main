"""Use the exact private SPI wait/address-clear routines in the demo."""
from pathlib import Path
import sys
source=Path('../sdlib.s').read_text()
names=('sdlib_wait_spi', 'sdlib_cl_r23_r20')
output=['#include <avr/io.h>', '#define SPI_SR _SFR_IO_ADDR(SPSR)', '.section .text']
for name in names:
    body=source.split(name+':\n',1)[1].split('/*',1)[0]
    output.extend(('.global '+name, name+':',body))
Path(sys.argv[1]).write_text('\n'.join(output))
