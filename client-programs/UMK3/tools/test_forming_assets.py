"""Storage contracts needed for native casting and mirrored shot drawing."""
import json,re,struct,unittest
from native_picture import asset_dir

class FormingAssetTests(unittest.TestCase):
 @classmethod
 def setUpClass(cls):
  cls.out=asset_dir();cls.bank=(cls.out/'MK.DAT').read_bytes();cls.meta=json.loads((cls.out/'forming.json').read_text())
 def test_cast_tags_bind_body_streams_and_forming_directories(self):
  h=(self.out/'psx_cast_assets.h').read_text()
  table=int(re.search(r'#define PSX_CAST_TABLE (\d+)',h)[1])
  for r in self.meta['programs']:
   pointer,length,release=struct.unpack_from('<IBB',self.bank,table+6*r['index'])
   self.assertEqual((pointer&0xffffff,length,release),(r['frames'],r['length'],r['release']))
   self.assertEqual(pointer>>24,18+r['index'])
 def test_capped_entry_and_terminal_records_are_empty(self):
  self.assertTrue(self.meta['runtime_enabled']);self.assertEqual(self.meta['forming_fields'],40)
  for r in self.meta['programs']:
   self.assertEqual(r['stored_orientations'],1)
   records=[self.bank[r['directory']+age*11:r['directory']+(age+1)*11] for age in range(40)]
   self.assertEqual(records[0],bytes(11));self.assertEqual(records[-1],bytes(11))
   for age,pose in enumerate(r['program']['poses']):
    if pose is None:self.assertEqual(records[age],bytes(11));continue
    p=r['pictures'][str(pose)]
    self.assertEqual(struct.unpack('<IBBhbh',records[age]),(p['offset'],p['width'],p['height'],*p['origin'],p['bound_left']))
 def test_palette_uses_creation_image_before_low_and_air_advance(self):
  for r in self.meta['programs']:
   if r['program']['kind'] in ('low','air'):
    self.assertEqual(r['initial_palette_frame'],0x1fac)
    self.assertEqual(next(p for p in r['program']['poses'] if p is not None),0x1fc4)

if __name__=='__main__':unittest.main()
