#!/usr/bin/env python3
"""Check visible solid/stripe identity in every shipped seven-pixel pose."""
from collections import Counter
from pathlib import Path
from verify_ball_art import parse_bank, decode, verify_contour

ROOT = Path(__file__).resolve().parents[1]
COLORS = (9, 10, 11, 12, 13, 14, 11)


def main():
    count = 0
    for file, positions in [('mode13_ball_banks_net.inc', 1),
                            ('mode13_ball_banks_low.inc', 4)]:
        text = (ROOT / file).read_text()
        banks = [parse_bank(text, f'PoolBallBank{i}') for i in range(3)]
        for number, color in enumerate(COLORS):
            for stripe in (False, True):
                frames = 8 if stripe else 4
                bank = banks[0 if number < 4 else 1] if stripe else banks[2]
                first = ((number % 4) * frames if stripe else 5 + number * 4) * positions
                for pose in range(frames * positions):
                    label = f'{file} ball {number + (9 if stripe else 1)} pose {pose}'
                    image = decode(bank, first + pose)
                    verify_contour(image, label)
                    pixels = Counter(p for row in image for p in row if p not in (1, 15))
                    assert set(pixels) == {8, color}, (label, pixels)
                    if stripe:
                        assert pixels[8] >= 10 and pixels[color] >= 5, (label, pixels)
                    else:
                        assert pixels[8] == 1 and pixels[color] >= 20, (label, pixels)
                    count += 1
    print(f'Ball identity: {count} poses/offsets retain white stripe caps or coloured solid faces: PASS')


if __name__ == '__main__':
    main()
