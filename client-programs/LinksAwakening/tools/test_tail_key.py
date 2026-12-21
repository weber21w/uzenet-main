"""Original Tail Key reward, text, gate substitution and generated patches."""
import json,re,unittest
from pathlib import Path
from compile_rooms import load
from room_assets import pixels,orient,rgb555
from export_ladx import dac
from ladx_rooms import assembly_bytes,section
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/combat'

class TailKeyAssets(unittest.TestCase):
    def test_original_reward_dialogues_and_open_room_patches(self):
        rewards=re.findall(r'^\s*db\s+(\w+)',section('data/chests/overworld.asm','RoomChestsTable'),re.M)
        self.assertEqual(rewards[0x41],'CHEST_TAIL_KEY')
        self.assertRegex((ROOT/'disassembly/src/constants/gameplay.asm').read_text(),r'CHEST_TAIL_KEY\s+EQU \$11')
        header=(OUT/'opening.h').read_text();start=int(re.search(r'#define OPENING_CHEST (\d+)',header)[1])
        offsets=list(map(int,re.search(r'dialogue_offsets\[\].*?\{([^}]+)',header)[1].split(',')))
        archive=(OUT/'DIALOG.DAT').read_bytes();mapping=[]
        for line in (ROOT/'disassembly/src/data/codepoint_to_tile.asm').read_text().splitlines():
            if re.match(r'\s*db ',line):mapping.extend(int(v.strip().replace('$','0x'),0) for v in line.split(';')[0].split('db',1)[1].split(','))
        for i,text in ((29,"You've got the Tail Key!  Now you can open the Tail Cave gate!"),(30,"Hunh?  A keyhole here?  It says, 'Tale Keyhole'")):
            at=offsets[i];encoded=archive[at+1:at+1+archive[at]*32]
            import textwrap
            lines=textwrap.wrap(text,16);expected=''.join(lines[j].ljust(16)+(lines[j+1] if j+1<len(lines) else '').ljust(16) for j in range(0,len(lines),2))
            self.assertEqual(encoded,bytes(mapping[ord(c)] for c in expected))
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes();world=json.loads((ROOT/'default/world/manifest.json').read_text())
        for room,obj,cell in ((0x41,0xa1,34),(0xd3,0xe3,16)):
            record=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==room)
            a=load(rom,world['rooms'][record],0,room,0,0,status=0x10 if room==0xd3 else 0,equipped=False);g=a['g']
            if room==0xd3:self.assertEqual(a['physical'][16],0xe3)
            pos=cell//10*16+cell%10;dest=cell//10*64+cell%10*2
            g.write(0xd711+pos,obj);g.wram[2][0x711+pos]=obj;g.setpair(2,0xd711+pos);g.setpair(1,0x9800+dest);g.call(0x300e)
            palette=list(map(dac,rgb555(a['palettes'][:64])));raw=(OUT/f'R{room:02X}.DAT').read_bytes()
            for q,off in enumerate((0,1,32,33)):
                tile=g.vram[0][0x1800+dest+off];attr=g.vram[1][0x1800+dest+off];addr=0x1000+(tile if tile<128 else tile-256)*16
                original=[palette[(attr&7)*4+c] for c in orient(pixels(g.vram[(attr>>3)&1][addr:addr+16]),attr)]
                at=start+q*33;native=[raw[11960+raw[at]*16+c] for b in raw[at+1:at+33] for c in (b>>4,b&15)]
                self.assertEqual(native,original,(room,q))

if __name__=='__main__':unittest.main(verbosity=2)
