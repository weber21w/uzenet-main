#!/usr/bin/env python3
"""Canonical release marker and official catalog parser interoperability."""
import importlib.util
from pathlib import Path
import struct
import sys
import tempfile
import unittest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from check_bundle import check,check_identity
from uzenet_rom_metadata import load

class ReleaseTests(unittest.TestCase):
    def setUp(self):self.metadata=load(ROOT/'official-rom.json')
    def test_marker_is_exactly_twenty_bytes_with_little_endian_build(self):
        metadata=dict(self.metadata,build=0x12345678)
        marker=b'UZROMID1UZWEB001\x78\x56\x34\x12'
        self.assertEqual(len(marker),20)
        self.assertEqual(check_identity(b'prefix'+marker+b'suffix',metadata)['build'],0x12345678)
    def test_truncated_wrong_and_duplicate_markers_are_rejected(self):
        prefix=b'UZROMID1UZWEB001'
        current=prefix+struct.pack('<I',self.metadata['build'])
        other=prefix+struct.pack('<I',1 if self.metadata['build']!=1 else 2)
        for payload in (prefix,prefix+b'\x00'*4,other,current+current):
            with self.assertRaises(AssertionError):check_identity(payload,self.metadata)
        with self.assertRaises(AssertionError):check_identity(b'UZROMID1BADROM01\1\0\0\0',self.metadata)
    def test_built_uze_matches_metadata_and_official_api_parser(self):
        rom=ROOT/'default/UZEBROWS.uze';identity=check(rom)
        self.assertEqual((identity['room_rom_id'],identity['build']),('UZWEB001',self.metadata['build']))
        api=ROOT.parent/'uzenet-api/rom_identity.py'
        if api.exists():
            spec=importlib.util.spec_from_file_location('official_browser_rom_identity',api)
            module=importlib.util.module_from_spec(spec);sys.modules[spec.name]=module;spec.loader.exec_module(module)
            self.assertTrue(module.validate_uze_identity(rom.read_bytes(),self.metadata['room_rom_id'],self.metadata['build']))
        canonical=ROOT.parent/'uzenet-uzebox-client/uzenet_rom_identity.h'
        if canonical.exists():self.assertEqual((ROOT/'firmware/release.h').read_bytes(),canonical.read_bytes())
    def test_source_archive_filters_operations_and_rejects_stale_content(self):
        import prepare_release
        original=prepare_release.ROOT
        try:
            with tempfile.TemporaryDirectory(prefix='uze-source-archive-test-') as temporary:
                directory=Path(temporary);source=directory/'project';source.mkdir();prepare_release.ROOT=source
                (source/'Makefile').write_text('version one')
                (source/'.env').write_text('excluded fixture')
                (source/'default').mkdir();(source/'default/object.o').write_bytes(b'build output')
                (source/'deployment').mkdir();(source/'deployment/inventory.json').write_text('operations metadata')
                (source/'deployment/remote-baseline.tar.gz').write_bytes(b'not public source')
                (source/'deployment/upgrade.py').write_text('frozen deployment source')
                archive=directory/'source.tar.gz';hashes=prepare_release.source_archive(archive)
                self.assertEqual(set(hashes),{'Makefile','deployment/upgrade.py'})
                (source/'Makefile').write_text('version two')
                with self.assertRaisesRegex(AssertionError,'differs'):prepare_release.verify_source_archive(archive)
        finally:prepare_release.ROOT=original

if __name__=='__main__':unittest.main(verbosity=2)
