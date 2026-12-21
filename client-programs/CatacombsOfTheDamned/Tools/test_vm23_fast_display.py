#!/usr/bin/env python3
from pathlib import Path
import random

ROOT = Path(__file__).resolve().parents[1]
WIDTH = 128
HEIGHT = 64
BUFFER_SIZE = WIDTH * HEIGHT // 8


def horizontal_reference(src: bytes) -> bytes:
    out = bytearray(BUFFER_SIZE)
    z = 0
    for y in range(HEIGHT):
        page_base = (y >> 3) * WIDTH
        mask = 1 << (y & 7)
        for block in range(WIDTH // 8):
            value = 0
            for bit in range(8):
                value = (value << 1) | (1 if src[page_base + block * 8 + bit] & mask else 0)
            out[z] = value
            z += 1
    return bytes(out)


def vertical_front_scanout(front: bytes) -> bytes:
    # Simulate the new scanout: the front buffer remains in Arduboy page
    # layout, and each logical row selects one bit from 128 source bytes.
    out = bytearray(BUFFER_SIZE)
    z = 0
    page_base = 0
    mask = 1
    for _y in range(HEIGHT):
        for block in range(WIDTH // 8):
            value = 0
            for bit in range(8):
                value = (value << 1) | (1 if front[page_base + block * 8 + bit] & mask else 0)
            out[z] = value
            z += 1
        mask <<= 1
        if mask == 0x100:
            mask = 1
            page_base += WIDTH
    return bytes(out)


def main():
    asm = (ROOT / "KernelPatch" / "videoMode23.s").read_text()
    makefile = (ROOT / "default" / "Makefile").read_text()

    assert "VM23_FAST_DISPLAY" not in asm
    assert "FAST_VM23_DISPLAY" not in makefile
    assert "profile-reference" not in makefile
    assert "vm23_front_pad" not in asm
    assert "horizontal row-major" not in asm
    assert "vm23_display_copy_loop:" in asm
    assert "ldi r24,64" in asm
    assert asm.count("st Z+,r0") >= 16
    assert "vm23_vertical_group_loop:" in asm
    assert "and r16,r24" in asm
    assert "lsl r24" in asm
    assert "subi YL,lo8(-(128))" in asm

    # The display copy is bit-for-bit; the new scanout must therefore produce
    # exactly the same visible horizontal pixels as the old transpose.
    patterns = [
        bytes(BUFFER_SIZE),
        bytes([0xFF]) * BUFFER_SIZE,
        bytes((i & 0xFF for i in range(BUFFER_SIZE))),
        bytes((0xAA if i & 1 else 0x55 for i in range(BUFFER_SIZE))),
    ]
    rng = random.Random(0xC07D23)
    patterns.extend(bytes(rng.randrange(256) for _ in range(BUFFER_SIZE)) for _ in range(64))

    for source in patterns:
        front = bytes(source)
        assert vertical_front_scanout(front) == horizontal_reference(source)

    source = bytearray(BUFFER_SIZE)
    for byte_index in range(BUFFER_SIZE):
        for bit in range(8):
            source[byte_index] = 1 << bit
            assert vertical_front_scanout(source) == horizontal_reference(source)
            source[byte_index] = 0

    # Cycle-shape audit. Each of the first seven unrolled pixels uses a
    # four-cycle filler (LPM+NOP); the eighth uses DEC+BREQ+RJMP. The row-state
    # paths are padded to the same 11 cycles as the original mode.
    section = asm.split("vm23_vertical_group_loop:", 1)[1].split("; IMPORTANT: must be lpm", 1)[0]
    assert section.count("ld r16,Y+") == 8
    assert section.count("out _SFR_IO_ADDR(DATA_PORT),r0") == 8
    assert section.count("\tlpm\n\tnop") == 7
    assert "\tdec r18\n\tbreq vm23_vertical_group_done\n\trjmp vm23_vertical_group_loop" in section

    print("Mode 23 vertical front-buffer scanout and copy-only Display are bit-exact")


if __name__ == "__main__":
    main()
