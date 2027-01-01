"""Flag predictions used by native C getters' BRMI/BRPL loop instructions."""
import unittest
from avr_c_stack import CStack


class Flags(CStack):
    def __init__(self,op,arg,value):
        self.pc=0;self.model_stop=-1;self.code={0:(2,op,arg,None)}
        self.r=[0]*32;self.r[18]=value;self.c=self.s=self.n=self.z=0
    def word(self,n):return self.r[n]|self.r[n+1]<<8


class NativeCFlags(unittest.TestCase):
    def test_dec_zero_sets_negative_for_the_variable_shift_loop_exit(self):
        c=Flags('dec','r18',0);self.assertFalse(c.before_step())
        self.assertEqual((c.n,c.s),(1,1))

    def test_inc_overflow_changes_signed_flag_but_not_negative_flag(self):
        c=Flags('inc','r18',127);c.before_step();self.assertEqual((c.n,c.s),(1,0))

    def test_dec_overflow_changes_signed_flag_but_not_negative_flag(self):
        c=Flags('dec','r18',128);c.before_step();self.assertEqual((c.n,c.s),(0,1))

    def test_logic_and_shift_update_negative_flag(self):
        c=Flags('or','r18,r18',128);c.before_step();self.assertEqual((c.n,c.s),(1,1))
        c=Flags('lsr','r18',255);c.before_step();self.assertEqual(c.n,0)
        c=Flags('asr','r18',255);c.before_step();self.assertEqual(c.n,1)

    def test_multiply_updates_carry_and_zero_without_touching_negative(self):
        c=Flags('mul','r18,r18',255);c.n=1;c.before_step();self.assertEqual((c.c,c.z,c.n),(1,0,1))
        c=Flags('mul','r18,r18',0);c.before_step();self.assertEqual((c.c,c.z),(0,1))


if __name__=='__main__':unittest.main()
