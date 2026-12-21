"""Original common fairy tile/flags, healing and non-overlapping SPI layout."""
import json,re,unittest
from pathlib import Path
from compile_rooms import load
from room_assets import pixels
from pack_sprites import pack
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/combat'

class FairyAssets(unittest.TestCase):
    def test_original_rom_tile_both_oam_flips_and_heal_amount(self):
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        self.assertEqual(rom[0xe157:0xe15b],bytes([0x20,0x21,0x20,1]))
        self.assertEqual(rom[0xe4c6:0xe4ca],bytes([0x3e,0x30,0x18,0xef]))
        world=json.loads((ROOT/'default/world/manifest.json').read_text())
        room=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==0xa0)
        a=load(rom,world['rooms'][room],0,0xa0,0,0,equipped=False)
        data=(OUT/'CUKEMAN.DAT').read_bytes();meta=json.loads((OUT/'cukeman.json').read_text());base=meta['fairy_base']
        for pose in range(2):
            tile,flags=rom[0xe157+pose*2:0xe159+pose*2]
            v=[*pixels(a['g'].vram[0][tile*16:tile*16+16]),*pixels(a['g'].vram[0][tile*16+16:tile*16+32])]
            expected=pack([(0,13,14,15)[v[y*8+(11-x if flags&32 else x-4)]] if 4<=x<12 else 0 for y in range(16) for x in range(16)])
            record=data[base+pose*150:base+(pose+1)*150];at=int.from_bytes(record[148:150],'little')
            self.assertEqual(data[at:at+128],expected,pose)
        fx=next(e for e in json.loads((OUT/'sfx.json').read_text()) if e['name']=='FAIRY')
        self.assertEqual((fx['channel'],fx['request'],fx['frames']),(1,1,34))

    def test_spi_assets_do_not_overlap_indexes_saves_text_or_scroll(self):
        meta=json.loads((OUT/'cukeman.json').read_text())
        def define(file,name):return int(re.search(r'#define '+name+r' (\d+)U',(OUT/file).read_text())[1])
        sf=define('sfx.h','SFX_BASE');size=define('sfx.h','SFX_BYTES')
        self.assertEqual(sf,0xf4e0);self.assertEqual(size,(OUT/'SFX.DAT').stat().st_size)
        self.assertEqual(define('sfx.h','SFX_BANK'),0)
        banks={0:[(0,21659,'scene'),(0x5800,0x6c00,'music map/cache'),
                  (0x6c00,0x6c00+(OUT/'SPRITES.DAT').stat().st_size,'sprite atlas'),
                  (0xf000,0xf000+98*12,'music index'),(0xf4c0,0xf4e0,'music prefix'),
                  (sf,sf+size,'effects')],
               1:[(meta['base'],meta['base']+meta['bytes'],'cuke/fairy'),
                  (0x0a00,0x0f00,'archive index'),
                  (0x0f00,0x0f50,'chainload cursor and mailbox'),
                  (0x0f50,0x0f56,'Tail Cave file progress'),
                  (0x1000,0x1000+354*6,'dungeon index'),(0x1900,0x1900+1700,'powder'),
                  (0x2000,0x4d00,'framebuffer'),(0x5000,0x5800,'font'),
                  (0x5800,0x5e00,'world index'),(0x6000,0x7768,'text font'),
                  (0x7800,0x7d00,'navigation'),(0x7d00,0x7d00+533,'terrain'),
                  (0x8000,0x9000,'dialogue prefix'),(0x9000,0x9059,'save/facts'),
                  (0x9100,0x9100+define('dungeons.h','TAIL_DIALOG_STRIDE'),'room text'),
                  (0x9200,0x8000+define('opening.h','DIALOG_BOOT_BYTES'),'dialogue tail'),
                  (0x9400,0x9680,'scroll attributes'),(0x9700,0x9780,'scroll palette'),
                  (0x9800,0x9800+define('opening.h','DIALOG_BYTES')-define('opening.h','DIALOG_BOOT_BYTES'),'streamed dialogue'),(0xa000,0xf000,'scroll pixels'),(0xf000,0xf100,'peer/chat text'),
                  (0xf100,0xf680,'chat banners'),(0xf780,0xfc80,'chat buffers'),(0xfc80,0xfc80+define('opening.h','NAV_BYTES')-1280,'airborne navigation')]}
        self.assertEqual((OUT/'DIALOG.DAT').read_bytes()[0x1000:0x1200],bytes(512))
        for bank,regions in banks.items():
            regions.sort()
            self.assertLessEqual(regions[-1][1],65536)
            for left,right in zip(regions,regions[1:]):self.assertLessEqual(left[1],right[0],(bank,left,right))
        (OUT/'fairy-layout.json').write_text(json.dumps(banks,indent=2))

if __name__=='__main__':unittest.main(verbosity=2)
