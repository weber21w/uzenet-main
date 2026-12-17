#!/usr/bin/env python3
"""Recover Oregon Trail's exact MECC boot/title HGR page from original Disk 1.

This is intentionally derived from the disk's real boot code, not a recreated
logo.  The boot path at $0A38 loads eleven pages to $7400-$7EFF via the loader
at $0B97 and calls $7400.  The loaded module's decompressor reads a packed HGR
stream beginning at $7623 and writes exactly 40*192 bytes to HGR page 2.

Disk-order DOS 3.3 sector sequence implied by the loader:
  $7400 <- track 1, sector 6
  ...
  $7D00 <- track 1, sector 15
  $7E00 <- track 2, sector 0

The original stream is column-major (192 scanlines for byte-column 0, then the
next byte-column), matching MECC's HGR routines.  We transpose it at build time
to the Uzebox renderer's row-major 40-byte scanline representation.  For flash
space/runtime speed, the exact row-major bytes are then re-packed with the same
MECC token grammar; this changes storage order only, never image pixels.
"""
from pathlib import Path
from PIL import Image
import argparse, hashlib, json

WBYTES=40
H=192
W=WBYTES*7
MODULE_BASE=0x7400
MODULE_SIZE=0x0B00
STREAM_ADDR=0x7623
STREAM_OFF=STREAM_ADDR-MODULE_BASE
EXPECTED_DISK_SHA256='eafcda20e184757c2395aaf7d39636bd5f649664631cc37487e55e4b062a22de'
EXPECTED_MODULE_SHA256='e1bfa427b2545ac8a849ac79d519a10f7507579ff3658769853c36ce13cbcd87'
EXPECTED_HGRROW_SHA256='d3b7bedde30922db0abda5504869382e4178b4219c2178a5df27309ac08cb020'

PALETTE={
    'black':(0,0,0),'white':(255,255,255),
    'purple':(196,64,255),'green':(32,220,80),
    'blue':(40,110,255),'orange':(255,130,20),
}

def sha256(data:bytes)->str:
    return hashlib.sha256(data).hexdigest()

def sector(disk:bytes, track:int, sec:int)->bytes:
    off=(track*16+sec)*256
    return disk[off:off+256]

def reconstruct_module(disk:bytes)->bytes:
    # Memory ascending $7400..$7EFF.  This is the inverse of $0B97's backwards
    # page loader for A=$02, Y=$00, $40=$0B and destination high byte $74.
    seq=[(1,s) for s in range(6,16)] + [(2,0)]
    module=b''.join(sector(disk,t,s) for t,s in seq)
    if len(module)!=MODULE_SIZE:
        raise ValueError('hidden $7400 module reconstruction has wrong size')
    # Exact first instructions of the real $7400 decompressor.
    sig=bytes.fromhex('a0 00 84 42 84 43 a9 23 85 3c a9 76 85 3d')
    if not module.startswith(sig):
        raise ValueError('hidden $7400 module signature does not match boot title decompressor')
    return module

def decode_mecc(data:bytes):
    out=bytearray(); i=0
    while i<len(data):
        token=data[i]; i+=1
        if token<=0x3f:
            n=token+1
            if i+n>len(data): raise ValueError('truncated literal run')
            out += data[i:i+n]; i+=n
        elif token==0xc0:
            return bytes(out), i
        elif token<0x80:
            n=(token&0x3f)+1
            if i>=len(data): raise ValueError('truncated byte run')
            out += bytes([data[i]])*n; i+=1
        else:
            n=(token&0x3f)+1
            if i+2>len(data): raise ValueError('truncated pair run')
            pair=data[i:i+2]; i+=2
            out += pair*n
    raise ValueError('MECC stream has no $C0 terminator')

def col_to_row(data:bytes)->bytes:
    if len(data)!=WBYTES*H:
        raise ValueError(f'expected {WBYTES*H} HGR bytes, got {len(data)}')
    return bytes(data[xb*H+y] for y in range(H) for xb in range(WBYTES))

def encode_mecc(data:bytes)->bytes:
    """Greedy encoder using the exact token grammar decoded from $7400."""
    out=bytearray(); i=0; n=len(data)
    while i<n:
        br=1
        while br<64 and i+br<n and data[i+br]==data[i]: br+=1
        pr=0
        if i+1<n:
            pair=data[i:i+2]; pr=1
            while pr<64 and i+2*pr+1<n and data[i+2*pr:i+2*pr+2]==pair: pr+=1
        if br>=3:
            out += bytes((0x40|(br-1),data[i])); i+=br; continue
        if pr>=2:
            out.append(0x80|(pr-1)); out += data[i:i+2]; i+=2*pr; continue
        start=i; i+=1
        while i<n and i-start<64:
            br=1
            while br<64 and i+br<n and data[i+br]==data[i]: br+=1
            pr=0
            if i+1<n:
                pair=data[i:i+2]; pr=1
                while pr<64 and i+2*pr+1<n and data[i+2*pr:i+2*pr+2]==pair: pr+=1
            if br>=3 or pr>=2: break
            i+=1
        ln=i-start
        out.append(ln-1); out += data[start:i]
    out.append(0xc0)
    return bytes(out)

def render_hgr_row(rowdata:bytes)->Image.Image:
    if len(rowdata)!=WBYTES*H: raise ValueError('bad HGR size')
    im=Image.new('RGB',(W,H),PALETTE['black']); pix=im.load()
    for y in range(H):
        row=rowdata[y*WBYTES:(y+1)*WBYTES]
        bits=[]; phases=[]
        for v in row:
            ph=(v>>7)&1
            for k in range(7):
                bits.append((v>>k)&1); phases.append(ph)
        for x,on in enumerate(bits):
            if not on: continue
            if (x>0 and bits[x-1]) or (x+1<W and bits[x+1]): c='white'
            elif phases[x]==0: c='purple' if (x&1)==0 else 'green'
            else: c='blue' if (x&1)==0 else 'orange'
            pix[x,y]=PALETTE[c]
    return im

def emit_inc(path:Path, packed:bytes):
    lines=[
        '/* Generated from the exact hidden boot-title module on original Disk 1.',
        ' * Source trace: boot $0A38 -> loader $0B97 -> module $7400 -> stream $7623.',
        ' * Pixels are exact; stream is build-time transposed/repacked for sequential Uzebox rows. */',
        '#include <avr/pgmspace.h>',
        f'#define MECC_BOOT_TITLE_PACKED_LEN {len(packed)}u',
        f'const uint8_t mecc_boot_title_pckrow[{len(packed)}] PROGMEM = {{'
    ]
    for i in range(0,len(packed),16):
        lines.append('  '+','.join(f'0x{x:02X}' for x in packed[i:i+16])+',')
    lines += ['};','']
    path.write_text('\n'.join(lines))

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('disk1',type=Path)
    ap.add_argument('outdir',type=Path)
    ap.add_argument('--c-inc',type=Path)
    args=ap.parse_args()
    disk=args.disk1.read_bytes()
    if len(disk)!=143360: raise SystemExit('Disk 1 is not a 143360-byte DOS 3.3 image')
    dh=sha256(disk)
    if dh!=EXPECTED_DISK_SHA256:
        raise SystemExit(f'Disk 1 SHA-256 differs from analyzed original: {dh}')
    module=reconstruct_module(disk)
    mh=sha256(module)
    if mh!=EXPECTED_MODULE_SHA256:
        raise SystemExit(f'hidden title module SHA-256 mismatch: {mh}')
    col,used=decode_mecc(module[STREAM_OFF:])
    if len(col)!=WBYTES*H:
        raise SystemExit(f'boot title decoded {len(col)} bytes, expected {WBYTES*H}')
    row=col_to_row(col)
    rh=sha256(row)
    if rh!=EXPECTED_HGRROW_SHA256:
        raise SystemExit(f'exact title HGR SHA-256 mismatch: {rh}')
    rowpack=encode_mecc(row)
    roundtrip,consumed=decode_mecc(rowpack)
    if roundtrip!=row or consumed!=len(rowpack):
        raise SystemExit('row-major runtime repack failed round-trip')

    out=args.outdir; out.mkdir(parents=True,exist_ok=True)
    (out/'MECC_BOOT_TITLE_MODULE_7400.bin').write_bytes(module)
    (out/'MECC_TITLE_ORIGINAL_STREAM.pck').write_bytes(module[STREAM_OFF:STREAM_OFF+used])
    (out/'MECC_TITLE_EXACT.hgrcol').write_bytes(col)
    (out/'MECC_TITLE_EXACT.hgr').write_bytes(row)
    (out/'MECC_TITLE_EXACT.pckrow').write_bytes(rowpack)
    render_hgr_row(row).save(out/'MECC_TITLE_EXACT.png')
    provenance={
        'source':'reference/disks/Oregon_Trail_Disk_1_of_2.dsk',
        'disk_sha256':dh,
        'boot_callsite':'$0A38',
        'loader':'$0B97',
        'load_destination':'$7400-$7EFF',
        'loaded_disk_sectors':['T1S%X'%s for s in range(6,16)]+['T2S0'],
        'module_entry':'$7400',
        'packed_stream':'$7623',
        'module_sha256':mh,
        'original_stream_bytes':used,
        'decoded_bytes':len(row),
        'hgr_row_sha256':rh,
        'runtime_row_repack_bytes':len(rowpack),
        'note':'Runtime repack changes storage order/compression only; decoded 280x192 HGR bytes are exact.'
    }
    (out/'MECC_TITLE_PROVENANCE.json').write_text(json.dumps(provenance,indent=2)+'\n')
    inc=args.c_inc or out/'mecc_boot_title.inc'; inc.parent.mkdir(parents=True,exist_ok=True)
    emit_inc(inc,rowpack)
    print('Exact MECC boot/title recovered from original Disk 1')
    print(f'  hidden module: $7400-$7EFF ({len(module)} bytes), sha256 {mh}')
    print(f'  original packed stream: $7623, {used} bytes including terminator')
    print(f'  decoded HGR: {len(row)} bytes, sha256 {rh}')
    print(f'  runtime row-major repack: {len(rowpack)} bytes')
    print(f'  preview: {out/"MECC_TITLE_EXACT.png"}')

if __name__=='__main__': main()
