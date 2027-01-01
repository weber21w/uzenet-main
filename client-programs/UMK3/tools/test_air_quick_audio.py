"""The native ordinary air attacks request the existing group0 voice clips."""
import unittest
from source_object_flags import function
from source_quick_audio import audio


class NativeAirQuickVoices(unittest.TestCase):
    def test_native_jump_up_variants_each_call_group_zero_before_their_strike(self):
        body=function('MKSTAT.C','do_jumpup_kick_punch')
        self.assertEqual(body.count('group_sound(0);'),2)
        for start in ('case JUP_PUNCH:','case JUP_KICK:'):
            branch=body[body.index(start):].split('break;',1)[0]
            self.assertLess(branch.index('group_sound(0);'),branch.index('air_strike('))

    def test_both_native_flip_attacks_call_the_same_group_before_the_strike(self):
        for name in ('do_flip_punch','do_flip_kick'):
            body=function('MKSTAT.C',name)
            self.assertEqual(body.count('group_sound(0);'),1)
            self.assertLess(body.index('group_sound(0);'),body.index('air_strike('))

    def test_the_existing_quick_voice_bank_covers_every_supported_air_attack(self):
        data=audio()
        self.assertEqual(data['groups'],[3,4,0,6,5,5,1,5])
        self.assertEqual({g*2+n for g in data['groups'] for n in (0,1) if g!=5},set(data['reachable']))
        self.assertEqual(data['voices'][10:12],[None,None])


if __name__=='__main__':unittest.main()
