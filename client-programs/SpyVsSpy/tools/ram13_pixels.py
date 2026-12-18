"""Decode the live Mode13 map, including tagged ROM overlays and band colour."""
from rom import ROOT


def decode(native, restore, prefix, vram_address, band):
    atlas=(ROOT/'data/ram13/rom-tiles.bin').read_bytes()
    packed=(ROOT/'data/ram13/packed.bin').read_bytes()
    lut=native[2048:2304];vram=bytearray(native[2304:2304+725]);slot=prefix
    for i in range(0,len(restore),3):
        low,high,bg=restore[i:i+3]
        address=low+256*(high & 15)
        if high & 128:
            vram[address-vram_address]=bg
        else:
            vram[address-vram_address]=slot;slot+=1
    out=bytearray()
    for y in range(196):
        for x in range(224):
            tile=vram[y//8*29+x//8];offset=y%8*4+x%8//2
            code=atlas[(tile-64)*32+offset] if tile>=64 else native[tile*32+offset]
            identity=(packed[code] >> (4*(x&1))) & 15
            out.append(band[y>=96] if identity==3 else lut[code+(x&1)])
    return bytes(out)
