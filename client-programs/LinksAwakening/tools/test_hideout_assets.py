"""Independent source-room, OAM geometry and compact actor codec checks."""
import json,unittest
from pathlib import Path
from compile_rooms import load
from room_assets import rgb555
from export_ladx import dac
from ladx_rooms import assembly_bytes,section
from pack_sprites import pack,partition,unpack
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/hideout'

class HideoutAssets(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.meta=json.loads((OUT/'manifest.json').read_text());cls.rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        cls.world=json.loads((ROOT/'default/world/manifest.json').read_text())

    def test_all_four_authored_rooms_and_native_neighbors(self):
        rooms=self.meta['rooms'];self.assertEqual([r['room'] for r in rooms],[240,224,225,226])
        for r in rooms:
            raw=(OUT/f'{r["room"]:02X}.bin').read_bytes();self.assertEqual(len(raw),self.meta['record_bytes'])
            self.assertEqual(list(raw[12092:12096]),r['neighbors'])
            for d,n in enumerate(r['neighbors']):
                if n!=255:self.assertEqual(rooms[n]['neighbors'][d^1],r['index'])
        self.assertEqual((ROOT/'default/combat/HIDEOUT.DAT').read_bytes(),b''.join((OUT/f'{r["room"]:02X}.bin').read_bytes() for r in rooms))

    def test_background_physics_and_music_match_original_loader(self):
        flags=assembly_bytes(section('data/objects/physics.asm','Indoors2ObjectPhysicFlags'))
        for r in self.meta['rooms']:
            raw=(OUT/f'{r["room"]:02X}.bin').read_bytes()
            rec=self.world['rooms'][next(s['record'] for s in self.world['slots'] if s['group']=='indoors_b' and s['index']==r['room'])]
            a=load(self.rom,rec,2,r['room'],21,0,equipped=True)
            self.assertEqual(a['physical'],bytes(r['physical']))
            self.assertEqual(raw[11880:11960],bytes(flags[o] for o in a['physical']))
            self.assertEqual(raw[12407],a['music'])
            colors=list(map(dac,rgb555(a['palettes'][:64])))
            expected=[colors[(attr&7)*4+c] for attr,t in zip(a['attrs'],a['tiles']) for c in t]
            actual=[raw[11960+raw[11520+i]*16+c] for i in range(320) for b in raw[i*32:(i+1)*32] for c in (b>>4,b&15)]
            self.assertEqual(actual,expected,r['room'])

    def test_source_oam_counts_retain_king_head_and_body(self):
        for r in self.meta['rooms']:
            for pose,s in enumerate(r['source_poses']):
                expected=6 if pose%6<4 and pose<12 else 3
                if r['room']==225:self.assertEqual(len(s['oam']),expected,(pose,s['oam']))
                elif r['room']==224:self.assertEqual(len(s['oam']),2)
                elif r['room']==226:self.assertEqual(len(s['oam']),2)
                else:self.assertEqual(len(s['oam']),5 if pose<2 else 4)

    def test_every_flat_and_partitioned_compact_frame_is_lossless(self):
        modes=set()
        for r in self.meta['rooms']:
            data=(OUT/f'{r["room"]:02X}.bin').read_bytes();frames=(OUT/f'{r["room"]:02X}-frames.bin').read_bytes()
            for i in range(r['frames']):
                raw=frames[i*128:(i+1)*128];rec=data[self.meta['atlas']+i*28:self.meta['atlas']+(i+1)*28]
                for flat in (False,True):
                    pointer=int.from_bytes(rec[26 if flat else 24:28 if flat else 26],'little');four=bool(pointer&32768);at=pointer&32767;modes.add(four)
                    self.assertGreaterEqual(at,self.meta['atlas']+r['frames']*28)
                    self.assertLess(at+ (128 if four else 64),len(data)+1)
                    if four:decoded=data[at:at+128]
                    else:
                        colors=self.meta['expansions'][rec[20]];self.assertEqual(list(rec[21:24]),colors[1:]);v=[colors[(b>>shift)&3] for b in data[at:at+64] for shift in (6,4,2,0)]
                        decoded=bytes(v[j]*16+v[j+1] for j in range(0,256,2))
                    expected=raw if flat or not any(rec[4:12]) else partition(raw)[8:]
                    self.assertEqual(decoded,expected,(r['room'],i,flat))
        self.assertEqual(modes,{False,True}) # Includes the five-color sword guard.

    def test_pose_rectangles_reconstruct_original_oam_colors(self):
        for r in self.meta['rooms']:
            raw=(OUT/f'{r["room"]:02X}.bin').read_bytes();frames=(OUT/f'{r["room"]:02X}-frames.bin').read_bytes();palette=raw[11960:12088]
            for pose,(parts,source) in enumerate(zip(r['poses'],r['source_poses'])):
                expected={(x,y):c for x,y,c in source['ink']};actual={}
                for x,y,frame in parts:
                    v=unpack(frames[frame*128:(frame+1)*128])
                    for i,c in enumerate(v):
                        if c:actual[x+i%16,y+i//16]=palette[c]
                self.assertEqual(actual,expected,(r['room'],pose))
                self.assertLessEqual(len(parts),4)
                self.assertLess(max(p[2] for p in parts),64)

    def test_flash_tables_match_embedded_room_records(self):
        from unittest.mock import patch
        from test_scanout import symbols
        build=ROOT/'default/chain-hideout';flash=(build/'combat.bin').read_bytes()
        with patch('test_scanout.artifact',lambda profile,suffix:build/('combat'+suffix)):
            sy=symbols('hideout')
        for name,offset,length in (('hideout_meta',self.meta['atlas'],lambda r:r['frames']*28),
                                   ('hideout_poses',self.meta['pose_meta'],lambda r:len(r['poses'])*13)):
            for i,r in enumerate(self.meta['rooms']):
                at=sy[name+'_offsets']+i*2
                at=sy[name]+int.from_bytes(flash[at:at+2],'little')
                raw=(OUT/f'{r["room"]:02X}.bin').read_bytes()
                self.assertEqual(flash[at:at+length(r)],raw[offset:offset+length(r)])

    def test_packed_background_cache_matches_every_original_tile(self):
        from unittest.mock import patch
        from test_scanout import symbols
        build=ROOT/'default/chain-hideout';flash=(build/'combat.bin').read_bytes()
        with patch('test_scanout.artifact',lambda profile,suffix:build/('combat'+suffix)):
            sy=symbols('hideout')
        for room,r in enumerate(self.meta['rooms']):
            raw=(OUT/f'{r["room"]:02X}.bin').read_bytes()
            for cell in range(320):
                tile=flash[sy['hideout_bg_tiles']+room*320+cell]
                palette=flash[sy['hideout_bg_palettes']+r['bg_palette_offset']+tile]
                colors=self.meta['bg_expansions'][palette];at=r['bg_base']+tile*16
                decoded=[colors[(v>>shift)&3] for v in raw[at:at+16] for shift in (6,4,2,0)]
                self.assertEqual(pack(decoded),raw[cell*32:(cell+1)*32],(room,cell))

    def test_linked_assembly_decode_with_aligned_palettes(self):
        from unittest.mock import patch
        from check_spi_scanout import SPI
        from test_scanout import symbols
        build=ROOT/'default/chain-hideout';flash=(build/'combat.bin').read_bytes()
        class Receiver(SPI):
            def io_read(self,port):
                assert self.cycles>self.ready,('Packed receive latch',self.cycles,self.ready)
                return super().io_read(port)
        with patch('test_scanout.artifact',lambda profile,suffix:build/('combat'+suffix)):
            sy=symbols('hideout');self.assertEqual(sy['hideout_expand']&511,0)
            for index,colors in enumerate(self.meta['expansions']):
                for start in (0,64,128,192):
                    cpu=Receiver('hideout');cpu.flash[:len(flash)]=flash
                    data=bytes(range(start,start+64));cpu.ram[0x4000:0x4040]=data
                    cpu.mem[0xfff:0x1081]=bytes([165])*130;cpu.r[24]=0;cpu.setword(22,0x4000);cpu.setword(20,0x1000);cpu.setword(18,sy['hideout_expand']+index*512)
                    cpu.r[16]=16;cpu.run(sy['ReadPackedRows'],-1)
                    expected=bytes(v for b in data for v in (colors[b>>6]*16+colors[(b>>4)&3],colors[(b>>2)&3]*16+colors[b&3]))
                    self.assertEqual(cpu.mem[0x1000:0x1080],expected)
                    self.assertEqual(cpu.mem[0xfff],165);self.assertEqual(cpu.mem[0x1080],165)
                    self.assertEqual(cpu.r[1],0);self.assertFalse(cpu.selected)
            self.assertEqual(sy['hideout_bg_expand']&511,0)
            for index,colors in enumerate(self.meta['bg_expansions']):
                for start in range(0,256,16):
                    cpu=Receiver('hideout');cpu.flash[:len(flash)]=flash
                    data=bytes(range(start,start+16));cpu.ram[0x4000:0x4010]=data
                    cpu.mem[0xfff:0x1021]=bytes([165])*34;cpu.r[24]=0;cpu.setword(22,0x4000);cpu.setword(20,0x1000);cpu.setword(18,sy['hideout_bg_expand']+index*512)
                    cpu.run(sy['ReadPackedTile'],-1)
                    expected=bytes(v for b in data for v in (colors[b>>6]*16+colors[(b>>4)&3],colors[(b>>2)&3]*16+colors[b&3]))
                    self.assertEqual(cpu.mem[0x1000:0x1020],expected)
                    self.assertEqual(cpu.mem[0xfff],165);self.assertEqual(cpu.mem[0x1020],165)
                    self.assertEqual(cpu.r[1],0);self.assertFalse(cpu.selected)

if __name__=='__main__':unittest.main(verbosity=2)
