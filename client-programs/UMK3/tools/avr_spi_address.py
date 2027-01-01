"""Decode the linked Read interface, retaining historical four-byte models.

AVR rounds the three-byte first argument to four argument registers. R25 is
undefined for that interface; pointer and length remain in R20/21 and R18/19.
The interface itself is checked by check_spi_read_avr against real linked C.
"""


def read_address(cpu,symbols):
    width=symbols.get('mk_spi_address_bytes',4)
    assert width in (3,4),('Unsupported linked SPI address interface',width)
    return int.from_bytes(bytes(cpu.r[22:22+width]),'little')
