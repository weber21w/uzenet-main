#!/usr/bin/env python3
"""Build the fixed 64 MiB UOSFS v1 image.

The first implementation is root-only but extent-capable. It deliberately uses
4 KiB allocation blocks so metadata fits comfortably in a few sectors while
large app/resources remain efficient.
"""
from pathlib import Path
import argparse, binascii, re, struct

IMAGE_BYTES=64*1024*1024
BLOCK=4096
BLOCKS=IMAGE_BYTES//BLOCK
BITMAP_BLOCK=1
ROOT_BLOCK=2
ROOT_BLOCKS=2
DATA_BLOCK=4
ROOT_ENTRIES=128
DIRENT=64
NAME=24
MAX_EXTENTS=8
MAGIC=b'UOSFS1\0\0'


def read_inc(path: Path) -> bytes:
    text=path.read_text()
    # Only parse bytes inside the generated array initializer.
    m=re.search(r'\{(.*)\}', text, re.S)
    if not m:
        raise SystemExit(f'no byte initializer in {path}')
    vals=[int(x,16) for x in re.findall(r'0x([0-9a-fA-F]{1,2})',m.group(1))]
    return bytes(vals)


def dirent(name: str, data: bytes, start: int, blocks: int, typ=2, flags=3) -> bytes:
    nb=name.encode('ascii')
    if not (1 <= len(nb) <= NAME): raise ValueError(name)
    if blocks<=0: raise ValueError('empty extent')
    head=struct.pack('<BBBBI',typ,flags,len(nb),1,len(data))+nb.ljust(NAME,b'\0')
    ext=struct.pack('<HH',start,blocks)+b'\0'*(4*(MAX_EXTENTS-1))
    out=head+ext
    assert len(out)==DIRENT
    return out


def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--root',type=Path,default=Path(__file__).resolve().parents[1])
    ap.add_argument('--output',type=Path,required=True)
    a=ap.parse_args()
    root=a.root
    files=[
        ('CALC.UVM',read_inc(root/'vm/generated/calculator.inc')),
        ('MINES.UVM',read_inc(root/'vm/generated/minesweeper.inc')),
        ('2048.UVM',read_inc(root/'vm/generated/puzzle2048.inc')),
    ]
    welcome=(b'UOSFS v1\r\n64 MiB virtual filesystem\r\n'
             b'4 KiB blocks; extent-based root directory.\r\n')
    files.append(('WELCOME.TXT',welcome))

    img=bytearray(4*BLOCK)  # metadata only; file is extended sparsely below
    bitmap=bytearray(BLOCK)
    for b in range(DATA_BLOCK): bitmap[b>>3] |= 1<<(b&7)
    directory=bytearray(ROOT_BLOCKS*BLOCK)
    payloads=[]
    cur=DATA_BLOCK
    for index,(name,data) in enumerate(files):
        nblocks=(len(data)+BLOCK-1)//BLOCK
        if nblocks<1: nblocks=1
        if cur+nblocks>BLOCKS: raise SystemExit('filesystem full')
        for b in range(cur,cur+nblocks): bitmap[b>>3] |= 1<<(b&7)
        directory[index*DIRENT:(index+1)*DIRENT]=dirent(name,data,cur,nblocks,2 if name.endswith('.UVM') else 1,3)
        payloads.append((cur,data,nblocks))
        cur+=nblocks

    # Superblock: CRC covers bytes 0..29 with crc field zero, then all remaining
    # bytes of the first 512-byte sector as zero.
    super_sector=bytearray(512)
    struct.pack_into('<8sBBHHHHHHIII',super_sector,0,MAGIC,1,12,ROOT_ENTRIES,BLOCKS,
                     BITMAP_BLOCK,ROOT_BLOCK,ROOT_BLOCKS,DATA_BLOCK,IMAGE_BYTES,1,0)
    crc=binascii.crc32(super_sector)&0xffffffff
    struct.pack_into('<I',super_sector,30,crc)
    img[0:512]=super_sector
    img[BITMAP_BLOCK*BLOCK:(BITMAP_BLOCK+1)*BLOCK]=bitmap
    img[ROOT_BLOCK*BLOCK:(ROOT_BLOCK+ROOT_BLOCKS)*BLOCK]=directory

    a.output.parent.mkdir(parents=True,exist_ok=True)
    with a.output.open('wb') as f:
        f.write(img)
        for block,data,nblocks in payloads:
            f.seek(block*BLOCK)
            f.write(data)
        f.seek(IMAGE_BYTES-1)
        f.write(b'\0')
    print(f'{a.output}: {IMAGE_BYTES} bytes, {BLOCKS} blocks')
    for name,data, in [(x[0],x[1]) for x in files]:
        print(f'  {name:24s} {len(data):5d} bytes')

if __name__=='__main__': main()
