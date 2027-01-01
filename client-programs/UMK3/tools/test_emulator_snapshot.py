"""Paused SRAM reads are coherent across CPU steps, writes and address wrapping."""
import unittest
from emulator_api import Api
class Fake(Api):
    def __init__(self):
        self.cache_sram=True;self._paused=True;self._sram=None;self.data=bytearray(n&255 for n in range(4096));self.reads=0
    def _memory(self,region,address,size):
        self.reads+=1
        return bytes(self.data[(address+n)&4095] for n in range(size))
class Snapshot(unittest.TestCase):
    def test_pause_shares_one_snapshot_and_preserves_wrapped_addresses(self):
        a=Fake();self.assertEqual(a.memory('SRAM',4090,16),bytes(list(range(250,256))+list(range(10))))
        self.assertEqual(a.memory('SRAM',256,4),bytes(range(4)));self.assertEqual(a.reads,1)
    def test_step_discards_snapshot_until_pause_is_confirmed(self):
        a=Fake();a.memory('SRAM',100,1);a._before(['RUN_TO 123']);a.data[100]=77
        self.assertFalse(a._paused);self.assertIsNone(a._sram)
        a._after('GET_STATE',{'paused':1});self.assertEqual(a.memory('SRAM',100,1),bytes([77]));self.assertEqual(a.reads,2)
    def test_writes_invalidate_even_when_the_avr_does_not_run(self):
        a=Fake();a.memory('SRAM',100,1);a._before(['WRITE_MEM SRAM 100 23']);a.data[100]=23
        a._after('GET_STATE',{'paused':1});self.assertEqual(a.memory('SRAM',100,1),bytes([23]));self.assertEqual(a.reads,2)
    def test_live_cpu_reads_are_never_cached(self):
        a=Fake();a._after('GET_STATE',{'paused':0});self.assertEqual(a.memory('SRAM',1,1),b'\x01');a.data[1]=99
        self.assertEqual(a.memory('SRAM',1,1),b'c');self.assertIsNone(a._sram)
if __name__=='__main__':unittest.main()
