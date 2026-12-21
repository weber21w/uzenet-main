"""Room decoder checks anchored to original command/macro semantics."""
import unittest
from ladx_rooms import decode, spawn, can_stand, physics_table, room_stream


class RoomsTests(unittest.TestCase):
    def test_house_and_door(self):
        objects, flags, warps = decode(0xA2)
        self.assertEqual(objects[34:37], bytes([0x52]*3))
        self.assertEqual(objects[44:47], bytes([0x5B,0xE2,0x5B]))
        self.assertEqual(warps,[bytes.fromhex('E1 10 A3 50 7C')])
        self.assertEqual(flags[45],3)  # door, not an empty visual overlay cell
        self.assertEqual(objects[65],0x0B)  # path overwrites the fence opening

    def test_clipped_tree_strips(self):
        a2, _, _ = decode(0xA2)
        a3, _, _ = decode(0xA3)
        b2, _, _ = decode(0xB2)
        self.assertEqual(a2[0],0x28)  # tree at FF: only lower right is visible
        self.assertEqual(list(a3[9:80:10]),[0x27,0x25,0x27,0x25,0x27,0x25,0x27,0x25])
        self.assertEqual(list(b2[70:80]),[0x26,0x25,0x26,0x25,0x26,0x25,0x26,0x25,0x26,0x25])

    def test_safe_spawns_and_obstacles(self):
        expected={0xA2:(72,88),0xA3:(72,120),0xB2:(72,88)}
        for room, start in expected.items():
            objects, flags, _ = decode(room)
            self.assertEqual(len(objects),80)
            table=physics_table()
            self.assertEqual(flags,bytes(table[obj] for obj in objects))
            self.assertEqual(spawn(flags),start)
            self.assertTrue(can_stand(flags,*start))
        _, a2, _ = decode(0xA2)
        self.assertFalse(can_stand(a2,72,87))  # house wall
        self.assertTrue(can_stand(a2,80,112))  # narrow fence opening
        self.assertFalse(can_stand(a2,72,112)) # feet overlap fence
        self.assertFalse(can_stand(a2,0,15))
        self.assertFalse(can_stand(decode(0xA3)[1],72,88)) # bushes at old spawn

    def test_unsupported_room_fails(self):
        with self.assertRaises(ValueError): room_stream(0xB3)


if __name__=='__main__': unittest.main(verbosity=2)
