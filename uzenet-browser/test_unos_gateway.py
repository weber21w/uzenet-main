import unittest
from unos_gateway import UnosCommands

class Tests(unittest.TestCase):
    def test_multiplexed_fragments(self):
        hello=b'\x20UNOS0001\x26\0\0\x35\0'
        radio=[b'Hello 5 0FFF',b'Buttons',b'Settings',b'SetFrameSamples 240',b'ButtonPlay 6',b'Pause',b'Resume',b'Stop',b'SetVolume 150',b'B'+bytes(15)]
        wire=hello+b''.join(b'\xf1'+bytes((len(c),))+c+b'\xf9\x16'+bytes(22) for c in radio)
        for split in range(len(wire)+1):
            g=UnosCommands();self.assertEqual(g.feed(wire[:split])+g.feed(wire[split:]),wire)
    def test_reject_unrelated_commands(self):
        hello=b'\x20UNOS0001\x26\0\0\x35\0'
        for c in (b'Stream file:/etc/passwd',b'ButtonPlay 0',b'ButtonPlay 7',b'SetVolume 151',b'SetVolume -1',b'A'+bytes(15),b'Hello 5 1FFF'):
            g=UnosCommands();g.feed(hello)
            with self.assertRaises(ValueError):g.feed(b'\xf1'+bytes((len(c),))+c)
        with self.assertRaises(ValueError):UnosCommands().feed(b'\xf1\x04Stop')

if __name__=='__main__':unittest.main()
