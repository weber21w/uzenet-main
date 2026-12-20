import importlib.util
import json
import tempfile
import unittest
import zlib
from pathlib import Path


def module(name):
    spec = importlib.util.spec_from_file_location(name, Path(__file__).parent.parent / "tools" / f"{name}.py")
    result = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(result)
    return result


class ToolsTest(unittest.TestCase):
    def test_publish_and_prepare(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            source = root / "roms"
            source.mkdir()
            small = b"UZEBOX" + bytes(1000)
            large = b"UZEBOX" + bytes(range(256)) * 1024
            (source / "SMALL.uze").write_bytes(small)
            (source / "LARGE.uze").write_bytes(large)
            manifest = module("build_manifest").build(source, root / "web", 42)
            for entry in manifest["roms"]:
                data = (root / "web" / entry["file_name"]).read_bytes()
                self.assertEqual(entry["file_size"], len(data))
                self.assertEqual(entry["crc32"], f"{zlib.crc32(data):08x}")
            self.assertEqual((root / "web/LARGE.UZE").read_bytes(), large)
            prep = module("prepare_sd").prepare
            prep(source / "SMALL.uze", root / "web/manifest.json", root / "sd", "https://example.org/manifest.json", 1)
            self.assertEqual((root / "sd/LARGE.UZE").stat().st_size, len(large))
            self.assertEqual((root / "sd/UZRECOVR.UZE").stat().st_size, 61952)
            self.assertEqual((root / "sd/UZUPD.JRN").read_bytes(), bytes(512))
            with self.assertRaises(ValueError):
                prep(source / "SMALL.uze", root / "web/manifest.json", root / "sd")
            manifest["roms"][0]["file_name"] = "../BAD.UZE"
            (root / "bad.json").write_text(json.dumps(manifest))
            with self.assertRaises(ValueError):
                prep(source / "SMALL.uze", root / "bad.json", root / "unsafe")
            self.assertFalse((root / "unsafe").exists())

    def test_companion_slots(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp);(root/'up.uze').write_bytes(b'UZEBOX'+bytes(1000))
            data={'roms':[{'file_name':'ASSET.DAT','file_size':3011,'kind':'asset'}]}
            (root/'manifest.json').write_text(json.dumps(data))
            module('prepare_sd').prepare(root/'up.uze',root/'manifest.json',root/'sd')
            self.assertEqual((root/'sd/ASSET.DAT').stat().st_size,3011)
            data['roms'][0]['file_name']='UZUPD.JRN'
            (root/'manifest.json').write_text(json.dumps(data))
            with self.assertRaises(ValueError):module('prepare_sd').prepare(root/'up.uze',root/'manifest.json',root/'bad')


if __name__ == "__main__":
    unittest.main()
