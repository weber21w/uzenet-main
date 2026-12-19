"""UART register addresses selected by the linked BL6 image.

Pre-selection archived ELFs used USART1. Retain that explicit legacy fallback
so the same checks can compare against preserved images.
"""
from types import SimpleNamespace


def uart_registers(symbols):
    port = symbols.get('bl_uart_port', 1)
    assert port in (0, 1), ('unsupported UART', port)
    base = 0xc0 + port * 8
    registers = dict(status=base, control=base+1, baud=base+4, data=base+6)
    if 'bl_uart_port' in symbols:
        for name, address in registers.items():
            assert symbols['bl_uart_' + name] == address, (name, address)
    return SimpleNamespace(port=port, **registers)
