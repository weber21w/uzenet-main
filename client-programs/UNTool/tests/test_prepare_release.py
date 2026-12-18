"""Reject incomplete/corrupt/stale release ROMs and keep generated metadata aligned."""
from pathlib import Path
import struct
import sys
import tempfile
import unittest
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from prepare_release import identity, validate_rom, card, verify_firmware_inputs
from build_firmware_dependency import add_one_m, ONE_M_OFFSET
from build_sd_release import pack_uze, ACTIVE


class ReleaseTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.TemporaryDirectory()
        root = Path(cls.work.name)
        factory = root/'factory.bin'
        factory.write_bytes(b'ESP test firmware' * 64)
        # Use the production dependency builder and packrom-layout implementation.
        import subprocess
        subprocess.run([sys.executable,str(ROOT/'tools/build_firmware_dependency.py'),str(factory),str(root/'fw.dep')],check=True,capture_output=True)
        dep = bytearray((root/'fw.dep').read_bytes())
        dep[104:112] = b'UZNETFW4'
        program = b'UZROMID1UNTOOL00'+struct.pack('<I',2026120905)+b'UzeNet Tool v1.2\0'
        header = bytearray(512)
        header[:6] = b'UZEBOX'
        struct.pack_into('<I',header,8,len(program))
        struct.pack_into('<I',header,334,zlib.crc32(program)&0xffffffff)
        helper = bytes(header)+program
        base = root/'base.uze'
        base.write_bytes(helper)
        packed = root/'UN_TOOL.UZE'
        pack_uze(base,dep,packed,b'public roots fixture'.ljust(32,b'\xff'),console=helper,terminal=helper,
            wifi=helper,bootjacker=helper,diagnostics=helper,enrollment=helper,installer=helper,serial_dump=helper,certificate_import=helper)
        cls.rom = packed.read_bytes()

    @classmethod
    def tearDownClass(cls):
        cls.work.cleanup()

    def test_identity(self):
        self.assertEqual(identity('#define UNTOOL_VERSION "1.2"\n#define UNTOOL_BUILD 2026120905UL\n'),('1.2',2026120905))
        with self.assertRaises(ValueError):identity('#define UNTOOL_BUILD 0UL')

    def test_valid_and_stale(self):
        validate_rom(self.rom,2026120905,'1.2')
        with self.assertRaises(ValueError):validate_rom(self.rom,2026120905,'1.1')
        with self.assertRaises(ValueError):validate_rom(self.rom,2026120904)
        with self.assertRaises(ValueError):validate_rom(self.rom[:61952],2026120905)

    def test_corruption_and_dirty_staging(self):
        for position in (512,61952+512,ACTIVE,len(self.rom)-1):
            broken=bytearray(self.rom);broken[position]^=1
            with self.assertRaises((ValueError,SystemExit)):validate_rom(broken,2026120905)

    def test_required_helper(self):
        for offset in (336,400,432,464):
            broken=bytearray(self.rom);broken[61952+offset:61952+offset+8]=b'\xff'*8
            with self.assertRaises((ValueError,SystemExit)):validate_rom(broken,2026120905)

    def test_both_firmware_inputs_match(self):
        dep=validate_rom(self.rom,2026120905)
        dual=add_one_m(dep,b'\x5a'*1048576)
        verify_firmware_inputs(dual,dual)
        with self.assertRaises(ValueError):verify_firmware_inputs(dep,dual)
        with self.assertRaises(ValueError):verify_firmware_inputs(dual,dep)
        changed=bytearray(dual);changed[ONE_M_OFFSET+42]^=1
        with self.assertRaises(ValueError):verify_firmware_inputs(changed,dual)
        changed=bytearray(dual);changed[512+42]^=1
        with self.assertRaises(ValueError):verify_firmware_inputs(changed,dual)

    def test_card_identity_and_escaping(self):
        rendered=card(dict(version='1.2',build=2026120905,file_size=len(self.rom),sha256='abc123',release_notes='<test> & notes'))
        for expected in ('v1.2','2026-12-09 build 2026120905','abc123','untool-2026120905','&lt;test&gt; &amp; notes'):
            self.assertIn(expected,rendered)
        self.assertIn('<div class="downloadActions"><a class="btn primary" href="/api/roms/37/download" download="UN_TOOL.UZE">',rendered)


if __name__ == '__main__':
    unittest.main()
