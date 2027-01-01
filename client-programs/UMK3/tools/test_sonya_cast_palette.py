"""Native energized windup, normal palette restoration and actual stored pixels."""
import hashlib,struct,unittest
from pathlib import Path
import numpy as np
from PIL import Image
from native_picture import asset_dir,Pictures
from psx_assets import Disc,Fighter
from source_forming import Cursor
from source_object_flags import SOURCE,function

class SonyaCastPalette(unittest.TestCase):
 @classmethod
 def setUpClass(cls):
  root=Path(__file__).resolve().parents[1];d=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')))
  try:cls.f=Fighter(d.get('SONYA/SONYA.BIN'),d.get('MK3.EXE'))
  finally:d.file.close()
 def test_script_switches_before_first_image_and_restores_on_field_twelve(self):
  self.assertIn('sonya_zap_pal,',(SOURCE/'MKANI.C').read_text())
  self.assertIn('player_swpal(current_proc,sbENG_p,current_proc->pa8);',function('MKGUYS.C','sonya_zap_pal'))
  cursor=Cursor(self.f,36);callbacks=[]
  for field in range(0,15,3):
   alive,_,_,calls=cursor.next();self.assertTrue(alive);callbacks.extend((field,c) for c in calls)
  self.assertEqual(callbacks,[(0,7),(12,5)])
 def test_all_five_stored_cast_images_match_the_source_palette_visits(self):
  out=asset_dir();pic=Pictures(out);bank=pic.bank;frames=pic.animation(3,36)
  directory=int(__import__('json').loads((out/'psx.json').read_text())['fighters'][2]['directory'])
  palette=np.frombuffer(bank[:16],np.uint8).astype(np.int32)
  colors=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=-1)
  raw=self.f.animation(36);self.assertEqual(len(raw),5)
  energized=self.f.frame_palette(raw[0]);self.assertNotEqual(energized,self.f.palette)
  self.assertEqual(self.f.u32(self.f.u32(raw[0])+12),0x80012280)
  for field,(pose,frame) in enumerate(zip(raw,frames)):
   native=self.f.image(pose,energized if field<4 else self.f.palette)
   canvas=native.transform((112,128),Image.Transform.AFFINE,(2,0,160,0,1.5,256-(114-self.f.ground/1.5)*1.5),Image.Resampling.NEAREST)
   rgba=np.asarray(canvas);delta=rgba[:,:,None,:3].astype(np.int32)-colors[None,None,1:,:]
   indices=(np.sum(delta*delta,axis=-1).argmin(axis=-1)+1).astype(np.uint8);indices[rgba[:,:,3]==0]=0
   used=np.argwhere(indices);top,left=used.min(axis=0);bottom,right=used.max(axis=0)+1;left=int(left)&~1;right=(int(right)+1)&~1
   expected=indices[top:bottom,left:right];a,w,x,h,y=struct.unpack_from('<IBbBb',bank,directory+frame*8)
   self.assertEqual((w,x,h,y),(right-left,left-24,bottom-top,top-38))
   packed=((expected[:,::2]<<4)|expected[:,1::2]).tobytes();self.assertEqual(bank[a:a+w*h//2],packed,(pose,'native energized/restored pixels'))

if __name__=='__main__':unittest.main()
