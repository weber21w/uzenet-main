"""Copy Gauntlet's three save slots into a newer cartridge, preserving its code."""
import argparse
import struct
import zlib
from pathlib import Path

def find(image,name):
    catalog=121*512
    if len(image)<catalog+512 or image[:8]!=b'UZEBOX\x01\x00' or image[catalog:catalog+4]!=b'GAF2':
        raise ValueError('Not a bundled Gauntlet cartridge')
    program=struct.unpack_from('<I',image,8)[0]
    if not 0<program<=61440 or zlib.crc32(image[512:512+program])!=struct.unpack_from('<I',image,334)[0]:
        raise ValueError('Cartridge firmware CRC is invalid')
    for record in range(catalog+32,catalog+512,32):
        if image[record:record+13].split(b'\0')[0]==name.encode('ascii'):
            size,sector=struct.unpack_from('<II',image,record+16)
            if sector*512<catalog+512:raise ValueError('Save extent overlaps firmware/catalog')
            return record,sector*512,size
    raise ValueError('This cartridge does not contain three-slot saves')

def transfer(old,new):
    _,source,size=find(old,'SAVES.DAT')
    _,target,target_size=find(new,'SAVES.DAT')
    if size!=3072 or target_size!=size or source+size>len(old) or target+size>len(new):
        raise ValueError('Invalid save extent')
    result=bytearray(new)
    result[target:target+size]=old[source:source+size]
    return bytes(result)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('old',type=Path,help='Your cartridge containing existing progress')
    parser.add_argument('new',type=Path,help='Newly downloaded cartridge')
    parser.add_argument('output',type=Path,help='New output file; existing files are never overwritten')
    args=parser.parse_args()
    data=transfer(args.old.read_bytes(),args.new.read_bytes())
    with args.output.open('xb') as f:f.write(data)
    print(f'Copied three save slots to {args.output}. Keep the originals as backups.')

if __name__=='__main__':main()
