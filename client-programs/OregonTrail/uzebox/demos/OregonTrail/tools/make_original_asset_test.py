#!/usr/bin/env python3
"""Build a 280x192 HGR framebuffer from real Oregon Trail .IMA artwork.

This is a display-path proof, not a reconstruction of an original game screen.
The output is exactly 7680 bytes: 40 HGR bytes for each of 192 rows, which is
also the proposed SPI-RAM background format for the Uzebox renderer.
"""
from pathlib import Path
import argparse
from mecc_ima_preview import parse_ima, unpack_bitmap, colmajor_to_rowmajor

W_BYTES = 40
H = 192


def decoded_records(path):
    out = {}
    for idx, flag, off, rec in parse_ima(path):
        u = unpack_bitmap(rec)
        if u:
            wb, h, col = u
            out[idx] = (wb, h, colmajor_to_rowmajor(wb, h, col))
    return out


def blit(dst, src, wb, h, xbyte, y0, transparent=False):
    if xbyte < 0 or y0 < 0 or xbyte + wb > W_BYTES or y0 + h > H:
        raise ValueError('blit outside framebuffer')
    for y in range(h):
        do = (y0+y)*W_BYTES + xbyte
        so = y*wb
        if not transparent:
            dst[do:do+wb] = src[so:so+wb]
        else:
            # Useful only for gallery construction. Preserve destination if an
            # entire encoded 7-pixel source byte is blank (00 or 80).
            for x in range(wb):
                v = src[so+x]
                if (v & 0x7f) != 0:
                    dst[do+x] = v


def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('prairie_ima', type=Path)
    ap.add_argument('output', type=Path)
    a=ap.parse_args()
    r=decoded_records(a.prairie_ima)
    needed=(0,1,2,3,5,6,7)
    missing=[i for i in needed if i not in r]
    if missing:
        raise SystemExit(f'missing decodable PRAIRIE records: {missing}')

    fb=bytearray(W_BYTES*H)

    # Three authentic wagon/ox animation frames across the top. These are
    # deliberately placed on even HGR byte columns so their artifact phase is
    # stable and the display test exercises moving-frame source art.
    for idx,x in ((0,1),(1,14),(2,27)):
        wb,h,data=r[idx]
        blit(fb,data,wb,h,x,8)

    # Small authentic objects from the same bank.
    for idx,x,y in ((5,3,70),(6,16,72),(7,27,65)):
        wb,h,data=r[idx]
        blit(fb,data,wb,h,x,y)

    # The original full-width prairie strip is 40 bytes wide. Repeat it near
    # the bottom so the framebuffer also tests a full 280-pixel source line.
    wb,h,data=r[3]
    assert wb == 40
    blit(fb,data,wb,h,0,142)
    blit(fb,data,wb,h,0,158)

    a.output.parent.mkdir(parents=True,exist_ok=True)
    a.output.write_bytes(fb)
    print(f'wrote {len(fb)} bytes ({W_BYTES} bytes x {H} rows)')
    return 0

if __name__=='__main__':
    raise SystemExit(main())
