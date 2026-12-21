"""Original overworld hazards, airborne navigation and linked collision rules."""
import re,unittest
from pathlib import Path
from unittest.mock import patch
from room_pack import read_pack
from ladx_rooms import physics_table
from test_scanout import AVR,symbols
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/combat'

class WorldFeather(unittest.TestCase):
    def test_ground_and_airborne_navigation_match_every_original_edge(self):
        raw=(OUT/'NAV.DAT').read_bytes();self.assertGreater(len(raw),1280)
        extra={raw[i]:int.from_bytes(raw[i+1:i+6],'little') for i in range(1280,len(raw),6)}
        self.assertEqual(len(extra),(len(raw)-1280)//6)
        flags=physics_table()
        for room in range(256):
            p=read_pack((ROOT/f'default/rooms/packs/0_{room:02X}_00_0.RPK').read_bytes())['parts']['physical']
            edge=[y*10 for y in range(8)]+[y*10+9 for y in range(8)]+list(range(10))+list(range(70,80))
            ground=sum(1<<i for i,c in enumerate(edge) if flags[p[c]] in (0,2,3,5,6,9,10))
            air=sum(1<<i for i,c in enumerate(edge) if flags[p[c]] in (7,0x50) or p[c]==0x69)
            self.assertEqual(int.from_bytes(raw[room*5:room*5+5],'little'),ground,room)
            self.assertEqual(extra.get(room,0),air,room)
        self.assertLessEqual(len(raw)-1280,0x380)

    def test_spike_marker_is_only_applied_to_original_spike_objects(self):
        flags=physics_table()
        for room in range(256):
            p=read_pack((ROOT/f'default/rooms/packs/0_{room:02X}_00_0.RPK').read_bytes())['parts']['physical']
            data=(OUT/f'R{room:02X}.DAT').read_bytes()[11880:11960]
            for c,o in enumerate(p):
                if o==0x69:self.assertEqual(data[c],0x52,(room,c))
                elif data[c]==0x52:self.fail(('Unexpected spike marker',room,c,o))

    def test_linked_flight_clears_hazards_and_preserves_solid_walls(self):
        folder=ROOT/'default/chain-overworld'
        with patch('test_scanout.artifact',lambda profile,suffix:folder/('combat'+suffix)):
            cpu=AVR('world');s=symbols('world')
        cpu.flash[:]=bytes(65536);program=(folder/'combat.bin').read_bytes();cpu.flash[:len(program)]=program
        cpu.mem[s['screen']]=4
        original_ground={0,2,3,5,6,9,10}
        for flying in (0,1,2):
            cpu.mem[s['world_jump_move']]=flying
            for f in range(256):
                cpu.mem[s['physics']+22]=f;cpu.r[24]=32;cpu.r[22]=32;cpu.r[1]=0
                cpu.run(s['Walkable'],-1)
                self.assertEqual(cpu.r[24],int(f in original_ground or flying and (f in (7,0x50) or flying==1 and f==0x52)),(f,flying))
        rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
        self.assertEqual(rom[0x14e2:0x14e6],bytes([0x3e,13,0xe0,0xf2]))

if __name__=='__main__':unittest.main(verbosity=2)
