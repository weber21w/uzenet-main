import hashlib
import json
import struct
import unittest
from PIL import Image
from export_world import OUT,SRC,tilemap
from export_ladx import bytes_in
from ladx_rooms import decode
from gb_offline import GB

class WorldTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.m=json.loads((OUT/'manifest.json').read_text());cls.rooms=(OUT/'ROOMS.BIN').read_bytes()

    def test_slots_records_and_directory(self):
        m=self.m;data=(OUT/'WORLD.DAT').read_bytes()
        magic,slots,size,directory,base,total=struct.unpack('<4sHHIII12x',data[:32])
        self.assertEqual((magic,slots,size,directory,total),(b'WLD1',800,400,32,len(data)))
        self.assertEqual(data[base:],self.rooms)
        self.assertFalse(m['errors']);self.assertFalse(m['skipped_graphics'])
        self.assertEqual(sum(s['valid'] for s in m['slots']),789)
        self.assertEqual(sum(r['empty'] for r in m['rooms']),2)
        for i,s in enumerate(m['slots']):
            offsets=struct.unpack_from('<II',data,32+i*8)
            if not s['valid']:self.assertEqual(offsets,(0xFFFFFFFF,)*2);continue
            r=m['rooms'][s['record']];self.assertFalse(r['empty'])
            self.assertEqual(tuple(base+t['offset'] for t in r['states']),offsets)
        for r in m['rooms']:
            for s in r['states']:
                raw=self.rooms[s['offset']:s['offset']+400]
                self.assertEqual(hashlib.sha256(raw).hexdigest(),s['sha256'])
        alts={r['label'] for r in m['rooms'] if r['label'].endswith('Alt')}
        self.assertEqual(alts,{'Overworld0EAlt','Overworld8CAlt','Overworld79Alt','Overworld06Alt',
                              'Overworld1BAlt','Overworld2BAlt','IndoorsAF5Alt'})

    def test_independent_physical_decoder(self):
        for index in (0xA2,0xA3,0xB2):
            r=self.m['rooms'][self.m['slots'][index]['record']]
            offset=r['states'][0]['offset']
            self.assertEqual(self.rooms[offset:offset+80],decode(index)[0])

    def test_all_graphics_pixels(self):
        packed=(OUT/'GRAPHICS.BIN').read_bytes();pixels=0
        for sheet in self.m['graphics']:
            image=Image.open(SRC/sheet['source']).convert('L')
            source=list(image.getdata());raw=packed[sheet['offset']:sheet['offset']+sheet['bytes']]
            decoded=[]
            for b in raw:decoded.extend(((b>>6)&3,(b>>4)&3,(b>>2)&3,b&3))
            expected=[source[(ty+y)*image.width+tx+x]//85
                      for ty in range(0,image.height,8) for tx in range(0,image.width,8)
                      for y in range(8) for x in range(8)]
            self.assertEqual(decoded,expected,sheet['source']);pixels+=len(decoded)
        self.assertEqual(pixels,1620864)

    def test_cpu_flags_stack_and_banking(self):
        # LD A,FF / ADD 1 => zero+carry; ADC 0 => 1; PUSH AF / XOR A / POP AF.
        code=bytes.fromhex('3E FF C6 01 CE 00 F5 AF F1')
        g=GB(code+bytes(65536-len(code)));g.run(0,len(code))
        self.assertEqual((g.r[7],g.f,g.sp),(1,0,0xD000))
        rom=bytearray(65536);rom[0x8000]=77;g=GB(rom)
        g.write(0x2000,2);self.assertEqual(g.read(0x4000),77)
        g.write(0xE123,99);self.assertEqual(g.read(0xC123),99)

if __name__=='__main__':unittest.main(verbosity=2)
