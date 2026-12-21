"""Every stored row extent agrees with the stored picture and its mirror."""
import json,struct,unittest
from pathlib import Path
import numpy as np

class SpriteBounds(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        p=Path(__file__).resolve().parents[1]/'build/actors'
        cls.bank=(p/'MK.DAT').read_bytes();cls.fighters=json.loads((p/'psx.json').read_text())['fighters']
    def test_layout_stores_one_bounds_orientation(self):
        self.assertEqual(sum(f['native_frames'] for f in self.fighters),1748) # Cyrax adds 190, Stryker 230 (8 baton toss), Smoke 218.
        self.assertTrue(all(f['bounds_orientations']==1 for f in self.fighters))
    def test_all_native_rows_match_both_actual_pixel_orientations(self):
        total=0
        for f in self.fighters:
            for n in range(f['native_frames']):
                a,w,dx,h,dy=struct.unpack_from('<IBbBb',self.bank,f['directory']+n*8)
                stored=np.frombuffer(self.bank[a+w*h//2:a+w*h//2+2*h],np.uint8).reshape(h,2)
                for face in (0,1):
                    b=np.frombuffer(self.bank[a:a+w*h//2],np.uint8).reshape(h,w//2)
                    pixels=np.stack((b>>4,b&15),axis=-1).reshape(h,w)
                    if face:pixels=pixels[:,::-1]
                    used=pixels!=0;nonempty=used.any(axis=1)
                    left=np.argmax(used,axis=1)&~1;right=(w+1-np.argmax(used[:,::-1],axis=1))&~1
                    expected=np.stack((np.where(nonempty,left,0),np.where(nonempty,right,0)),axis=1)
                    actual=stored.astype(int).copy()
                    if face:
                        active=actual[:,0]!=actual[:,1];actual=np.stack((w-actual[:,1],w-actual[:,0]),axis=1);actual[~active]=0
                    self.assertTrue(np.array_equal(actual,expected),(f['name'],n,face,'native pixel row bounds differ'))
                total+=h
        self.assertEqual(total,110102) # six fighters 81176, Stryker 14774 (8 baton-toss frames 540), Smoke 14152

if __name__=='__main__':unittest.main()
