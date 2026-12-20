"""Bind only this image's payload destinations; retain full catalog CRC checks."""
import struct,zlib
from pathlib import Path
def generate(root,course,destination):
 data=(root/'assets/MMASSETS.DAT').read_bytes();count=struct.unpack_from('<H',data,6)[0]
 entries=[struct.unpack_from('<HHIIIII8s',data,512+i*32) for i in range(count)]
 selected=[e for e in entries if course<0 or e[1] in (course,65535)]
 rows=[]
 for kind,c,source,offset,n,crc,target,_ in selected:
  assert offset%512==0 and n<65536 and zlib.crc32(data[offset:offset+n])==crc
  wire=target if kind==6 else (target&65534)|(target>>16)
  assert kind<32 and wire<65536
  rows.append(bytes(((c if c!=65535 else 7)*32+kind,))+struct.pack('<HHHI',wire,n,offset//512,crc))
 text=f'/* Generated exact destinations for course {course}. */\n#define MM_BOUND_COUNT {count}\n#define MM_LOCAL_COUNT {len(rows)}\n#define MM_BOUND_BYTES {len(data)}UL\n#define MM_BOUND_CATALOG_CRC 0x{zlib.crc32(data[512:512+count*32]):08x}UL\n'
 text+='static const uint8_t bound_catalog[MM_LOCAL_COUNT*11] PROGMEM={'+','.join(str(x) for row in rows for x in row)+'};\n'
 lengths=[next(e[4]for e in selected if e[0]==kind and e[1]==course)for kind in(5,13,16,17)]if course>=0 else [0]*4
 text+='static const uint16_t bound_ready_lengths[4] PROGMEM={'+','.join(map(str,lengths))+'};\n'
 Path(destination).write_text(text)
