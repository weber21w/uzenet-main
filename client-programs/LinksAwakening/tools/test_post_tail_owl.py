"""Source-ROM owl placement, dialogue, wing rectangle and annex memory bounds."""
import json,re,unittest
from pathlib import Path
from room_pack import read_pack
from pack_sprites import unpack,pack
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/combat'


class PostTailOwl(unittest.TestCase):
    def test_original_map_dialogue_and_complete_streamed_message(self):
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        # MapSpecialLocationNamesTable[D2] -> lookup[4] -> Dialog0C2.
        self.assertEqual(rom[0x4000+0x1959+0xd2],4)
        self.assertEqual(rom[0x4000+0x1909+4],0xc2)
        text=(ROOT/'disassembly/src/text/dialog_2.asm').read_text().split('Dialog0C2::',1)[1].split('\nDialog',1)[0]
        source=''.join(re.findall(r'"([^"]*)"',text))
        entry=json.loads((OUT/'dialogue.json').read_text())[-1]
        self.assertEqual((entry['id'],entry['text']),('0C2',source))
        mapping=[]
        for line in (ROOT/'disassembly/src/data/codepoint_to_tile.asm').read_text().splitlines():
            if re.match(r'\s*db ',line):mapping.extend(int(v.strip().replace('$','0x'),0) for v in line.split(';')[0].split('db',1)[1].split(','))
        h=(OUT/'opening.h').read_text();boot=int(re.search(r'DIALOG_BOOT_BYTES (\d+)U',h)[1])
        data=(OUT/'DIALOG.DAT').read_bytes()
        self.assertLessEqual(boot,0x1400)
        self.assertLessEqual(len(data)-boot,0x800)
        self.assertEqual(data[boot:],bytes([len(entry['pages'])])+bytes(mapping[ord(c)] for p in entry['pages'] for c in p))
        self.assertEqual(' '.join(' '.join(p[:16]+' '+p[16:] for p in entry['pages']).split()),' '.join(source.split()))

    def test_original_wing_oam_and_exact_32_pixel_rectangle(self):
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        oam=rom[6*0x4000+0x2a3f:6*0x4000+0x2a4f]
        self.assertEqual(oam,bytes([0,248,124,1,0,0,126,1,0,8,126,33,0,16,124,33]))
        p=read_pack((ROOT/'default/rooms/packs/0_D2_00_0.RPK').read_bytes())['parts']
        self.assertIn(bytes([4,5,65]),p['entities'])
        obj=p['sprites_4bpp'];expected=[0]*512
        for dy,dx,tile,flags in zip(*[iter(oam)]*4):
            dx=(dx-256 if dx&128 else dx)+8;v=unpack(obj[tile*32:(tile+2)*32])
            for y in range(16):
                for x in range(8):
                    c=v[y*8+(7-x if flags&32 else x)]
                    if c:expected[y*32+dx+x]=(0,12,13,15)[c]
        meta=json.loads((OUT/'cukeman.json').read_text());data=(OUT/'CUKEMAN.DAT').read_bytes()
        self.assertLessEqual(len(data),0xa00)
        for half in range(2):
            record=data[meta['owl_base']+half*150:meta['owl_base']+(half+1)*150]
            self.assertEqual(record[4:12],bytes(8))
            at=int.from_bytes(record[148:150],'little')
            self.assertEqual(data[at:at+128],pack([expected[y*32+half*16+x] for y in range(16) for x in range(16)]))

if __name__=='__main__':unittest.main(verbosity=2)
