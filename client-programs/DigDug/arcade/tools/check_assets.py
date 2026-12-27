#!/usr/bin/env python3
"""Pin the supplied arcade set against the MAME Dig Dug revision-2 definition."""
from pathlib import Path
import hashlib,json,re,zlib
root=Path(__file__).resolve().parents[2];reference=root/'arcade/reference/mame-digdug.cpp'
source=reference.read_text();definition=re.search(r'ROM_START\(\s*digdug\s*\)(.*?)ROM_END',source,re.S);assert definition
records=[]
for name,length,crc,sha1 in re.findall(r'ROM_LOAD\(\s*"([^"]+)"\s*,\s*0x[0-9a-f]+\s*,\s*(0x[0-9a-f]+)\s*,\s*CRC\(([0-9a-f]+)\)\s*SHA1\(([0-9a-f]+)\)',definition[1]):
    data=(root/'assets/arcade'/name).read_bytes()
    assert len(data)==int(length,16) and zlib.crc32(data)==int(crc,16) and hashlib.sha1(data).hexdigest()==sha1,name
    records.append({'name':name,'bytes':len(data),'crc32':crc,'sha256':hashlib.sha256(data).hexdigest()})
assert len(records)==19,len(records)
manifest={'set':'digdug (Namco rev 2)','files':records,
          'definition_source':'https://github.com/mamedev/mame/blob/master/src/mame/namco/digdug.cpp',
          'definition_sha256':hashlib.sha256(reference.read_bytes()).hexdigest(),
          'driver_reference':'https://github.com/Suspence00/digdug-decomp/tree/c3282c557b0f531213458d2bcad578c0ac783725',
          'driver_license':'MIT; arcade/COPYING.decomp.txt'}
(root/'arcade/reference/rom-provenance.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(f'Arcade ROMs: PASS ({len(records)} supplied files match Namco revision 2, size/CRC32/SHA1 checked; SHA256 manifest saved)')
