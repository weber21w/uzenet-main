"""Translate legacy SNES test inputs to Joust's NES-style eight-bit layout."""
def kernel_buttons(buttons):
    return (buttons & ~0x103) | ((buttons >> 8) & 1) | ((buttons & 1) << 1)
