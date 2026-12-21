"""Independent ROM/source comparisons for the offline graphics adapter."""
import json
import struct
import unittest
from export_ladx import ROOT, SRC, png_tiles, rgb_values, bytes_in, block
from compile_rooms import load, pack_room
from room_assets import AssetGB, rgb555
from room_pack import read_pack, render_pack
from gb_offline import GB
from room_assets import pixels, orient


class RoomAssetsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        cls.world=json.loads((ROOT/'default/world/manifest.json').read_text())

    def test_banked_memory_dma(self):
        g=AssetGB(self.rom)
        g.write(0xD123,7); g.write(0xFF70,2); g.write(0xD123,9)
        self.assertEqual(g.read(0xF123),9)
        g.write(0xFF70,0); self.assertEqual(g.read(0xD123),7)
        g.write(0xFF4F,1); g.write(0x8123,11)
        g.write(0xFF4F,0); self.assertEqual(g.read(0x8123),0)
        g.bank=0x2C
        for a,v in ((0xFF51,0x40),(0xFF52,0),(0xFF53,0),(0xFF54,0),(0xFF55,0)):
            g.write(a,v)
        self.assertEqual(g.vram[0][:16],self.rom[0x2C*16384:0x2C*16384+16])
        self.assertEqual(g.vram[1][0x123],11)

    def test_fast_copy_matches_original(self):
        for length in (1,16,257):
            fast,slow=AssetGB(self.rom),GB(self.rom)
            for g in (fast,slow):
                g.sp=0xCFFF; g.bank=0x2C
                g.setpair(0,length); g.setpair(1,0xC100); g.setpair(2,0x4000)
                g.push(0xFFFF); g.run(0x2914)
            self.assertEqual(fast.mem[0xC100:0xC100+length],slow.mem[0xC100:0xC100+length])
            self.assertEqual((fast.r,fast.f,fast.sp),(slow.r,slow.f,slow.sp))

    def test_mabe_source_and_pack(self):
        record=self.world['rooms'][self.world['slots'][0xA2]['record']]
        asset=load(self.rom,record,0,0xA2,0,0)
        source=png_tiles('world/ow_mabe_village.cgb.png')
        from room_assets import pixels
        for i,tile in enumerate(source):
            self.assertEqual(pixels(asset['g'].vram[0][0x1000+i*16:0x1010+i*16]),bytes(tile))
        body=(SRC/'data/palettes/overworld.asm').read_text().split('OverworldPalette03::')[1].split('OverworldPalette04::')[0]
        # Source rgb comments round differently; compare the original 5-bit levels.
        expected=rgb_values(body)[:32]
        actual=rgb555(asset['palettes'][:64])
        self.assertTrue(all(abs(a-b)<=8 for aa,bb in zip(actual,expected) for a,b in zip(aa,bb)))
        data,sections,count,animation=pack_room(asset,[],[])
        pack=read_pack(data)
        from compile_rooms import render
        self.assertEqual(render_pack(pack).tobytes(),render(asset).tobytes())
        # Independently reconstruct every tile from the source PNG sheets and
        # assembly attributes (not the ROM loader or packed reference image).
        sources={i:t for i,t in enumerate(source)}
        sources.update({i+32:t for i,t in enumerate(png_tiles('world/overworld_landscape.cgb.png'))})
        sources.update({i+240:t for i,t in enumerate(png_tiles('world/overworld_1.cgb.png')[:16])})
        # Initial loader increments the animation offset to frame 1.
        sources.update({i+108:t for i,t in enumerate(png_tiles('world/animated_tiles.w32.cgb.png')[36:40])})
        objects=bytes_in(block('data/rooms_gbc_overlays/overworld_a.asm','RoomGBCOverlayA2'))
        lookup=bytes_in((SRC/'data/objects_tilemaps/overworld.cgb.asm').read_text())
        attrs=bytes_in(block('data/object_attributes/overworld_a.asm','OverworldObjectsAttrmap_01'))
        for pos,obj in enumerate(objects):
            for q in range(4):
                attr=attrs[obj*4+q]; tile=sources[lookup[obj*4+q]]
                expected=bytes(tile[(7-y if attr&64 else y)*8+(7-x if attr&32 else x)]
                               for y in range(8) for x in range(8))
                cell=(pos//10*2+q//2)*20+pos%10*2+q%2
                self.assertEqual(asset['tiles'][cell],expected)
        self.assertGreater(animation['extra_patterns'],0)
        self.assertNotEqual(render_pack(pack,0).tobytes(),render_pack(pack,16).tobytes())
        self.assertEqual(render_pack(pack,0).tobytes(),render_pack(pack,256).tobytes())
        broken=bytearray(data); struct.pack_into('<I',broken,16,len(data)+1)
        with self.assertRaises(ValueError): read_pack(broken)

    def test_animation_intro_and_loop_against_rom(self):
        record=self.world['rooms'][self.world['slots'][256+0x54]['record']]
        asset=load(self.rom,record,1,0x54,2,0)
        data,_,_,animation=pack_room(asset,[],[])
        # The loader initializes additional unused tiles once; compaction may
        # discard that intro when none of those tiles appear in this room.
        from room_animation import capture
        self.assertEqual(capture(asset)['loop'],256)
        self.assertLessEqual(animation['source_frames'],256)
        pack=read_pack(data); g=asset['g']
        from compile_rooms import render
        for frame in range(768):
            if frame:
                g.mem[0xFFA6]=frame&255; g.mem[0xFFE7]=frame&255
                g.call(0x1BD2,0x2C)
            if frame in (0,3,64,255,256,257,511,512,767):
                asset['tiles']=[]
                for tile,attr in zip(asset['ids'],asset['attrs']):
                    offset=0x1000+(tile if tile<128 else tile-256)*16
                    asset['tiles'].append(orient(pixels(g.vram[(attr>>3)&1][offset:offset+16]),attr))
                self.assertEqual(render_pack(pack,frame).tobytes(),render(asset).tobytes(),frame)

    def test_switch_blocks_are_loaded(self):
        record=self.world['rooms'][self.world['slots'][256+0x22]['record']]
        asset=load(self.rom,record,1,0x22,1,0)
        self.assertFalse(asset['missing'])
        g=asset['g']
        # Original state-0 pointer table gives the lowered and raised patterns.
        for dst,ptr in ((0x1040,0x1ED1),(0x1080,0x1ED3)):
            address=self.rom[ptr]|self.rom[ptr+1]<<8
            start=0x2C*16384+address-16384
            self.assertEqual(g.vram[0][dst:dst+64],self.rom[start:start+64])


if __name__=='__main__': unittest.main()
