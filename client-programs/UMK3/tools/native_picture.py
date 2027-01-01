"""Inspect actual native picture IDs instead of retired animation labels."""
import json,os,re,struct
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
def asset_dir():return Path(os.environ.get('UMK3_CHECK_ASSETS',ROOT/'build/actors'))


class Pictures:
    def __init__(self,out=None):
        self.out=Path(out or asset_dir())
        self.bank=(self.out/'MK.DAT').read_bytes()
        self.own=int(re.search(r'PSX_OWN_TABLE (\d+)',(self.out/'psx_assets.h').read_text())[1])
        self.slots={r['engine_slot']:n for n,r in enumerate(json.loads((self.out/'psx.json').read_text())['fighters'])}
    def animation(self,fighter,animation):
        """Native SPI animation directory; indices 0..39 are common art."""
        slot=self.slots[fighter]
        directory=struct.unpack_from('<I',self.bank,self.own+(slot*16+1)*4)[0]
        address,count=struct.unpack_from('<IB',self.bank,directory+animation*5)
        assert 0<count<256,(fighter,animation,'empty native animation')
        return list(struct.unpack_from('<'+'H'*count,self.bank,address))
    @staticmethod
    def shown(scene,player=0):
        """The presented buffer's full DrawStamp, excluding face/slot flags."""
        front=scene.raw('walk_front',1)[0];assert front in (61,62),front
        if 'mk_draw_stamps' in scene.symbols:
            stride=scene.symbols['mk_draw_stamp_bytes']
            offset=((front-61)*2+player)*stride
            return int.from_bytes(scene.raw('mk_draw_stamps',offset+2)[offset:offset+2],'little')&511
        offset=168+(front-61)*12+player*6
        return int.from_bytes(scene.raw('walk_cache',192)[offset:offset+2],'little')&511
