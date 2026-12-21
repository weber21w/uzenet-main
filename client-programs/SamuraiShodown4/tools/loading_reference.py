"""Independent one-bit reference for the red-on-white loading bar."""
def loading_bitmap(pixels=0):
    assert 0<=pixels<=160
    bitmap=bytearray(20)
    for x in range(pixels):bitmap[x//8]|=128>>(x&7)
    return bytes(bitmap)
