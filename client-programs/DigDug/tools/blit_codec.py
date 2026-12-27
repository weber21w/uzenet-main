"""Lossless 32-byte pair stream: opaque LUT code, partial pair, or transparent."""
from mode13_sprite_atlas import EXTENDED_TO_STANDARD

STANDARD_TO_EXTENDED = {pair: code for code, pair in enumerate(EXTENDED_TO_STANDARD[:225])}

def encode(pixels):
    result = []
    for pair in pixels:
        low, high = pair & 15, pair >> 4
        result.append(255 if pair == 255 else 225+low if high == 15 else
                      240+high if low == 15 else STANDARD_TO_EXTENDED[pair])
    return result

def decode(codes):
    return [EXTENDED_TO_STANDARD[c] if c < 225 else
            (c-225)|240 if c < 240 else ((c-240)<<4)|15 if c < 255 else 255
            for c in codes]
