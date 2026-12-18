#!/usr/bin/env python3
"""Check packed metadata and shorter replacements in real UZE files.

Build PackRom first, then run:
    python3 test_metadata.py [path/to/packrom]
"""
import pathlib
import subprocess
import sys
import tempfile
import unittest


PACKROM = (
    pathlib.Path(sys.argv.pop(1)).resolve()
    if len(sys.argv) > 1
    else pathlib.Path(__file__).resolve().with_name("packrom")
)
FIELDS = {"name": (14, 32), "author": (46, 32), "desc": (339, 64)}
PAYLOAD = bytes(range(256))
ICON = bytes([0x55]) * 256
ICON_RGB = bytes([0xA0, 0x40, 0x40]) * 256
DEPENDENCY = b"PackRom dependency regression\x00\xff"


class MetadataTests(unittest.TestCase):
    def setUp(self):
        # Keep fixtures beside the executable so Windows PackRom also works
        # when these tests are launched through WSL.
        self.temp = tempfile.TemporaryDirectory(
            prefix="metadata-test-", dir=PACKROM.parent
        )
        self.addCleanup(self.temp.cleanup)
        self.root = pathlib.Path(self.temp.name)
        records = []
        for offset in range(0, len(PAYLOAD), 16):
            record = bytes([16, offset >> 8, offset & 255, 0])
            record += PAYLOAD[offset:offset + 16]
            records.append(":" + record.hex() + f"{-sum(record) & 255:02x}")
        (self.root / "input.hex").write_text(
            "\n".join(records) + "\n:00000001FF\n"
        )
        (self.root / "icon.raw").write_bytes(ICON_RGB)
        (self.root / "data.bin").write_bytes(DEPENDENCY)

    def invoke(self, *args):
        result = subprocess.run(
            [str(PACKROM), *args], cwd=self.root, capture_output=True,
        )
        self.assertEqual(result.returncode, 0, repr(result.stderr))
        self.log = result.stderr.replace(b"\r\n", b"\n")

    def pack(self, properties, source="input.hex", output="output.uze",
             flags=(), tail_flags=()):
        (self.root / "info.properties").write_text(properties, encoding="ascii")
        self.invoke(*flags, source, output, "info.properties", *tail_flags)
        return (self.root / output).read_bytes()

    def assert_fields(self, image, values, full_width=False):
        for field, value in values.items():
            offset, size = FIELDS[field]
            limit = size if full_width else size - 1
            expected = value.encode("ascii")[:limit].ljust(size, b"\0")
            self.assertEqual(image[offset:offset + size], expected, field)

    def test_empty_short_boundary_and_overlong_values(self):
        for length in (0, 1, 30, 31, 32, 33, 62, 63, 64, 65, 90):
            with self.subTest(length=length):
                values = {field: field[0].upper() * length for field in FIELDS}
                image = self.pack(
                    "".join(f"{key}={value}\n" for key, value in values.items())
                )
                self.assert_fields(image, values)
                self.assertEqual(image[512:], PAYLOAD)
                self.assertEqual(
                    self.log.count(b"truncated to"),
                    sum(length >= size for _, size in FIELDS.values()),
                )
                self.assertNotIn(b"older bootloaders/tools", self.log)

    def test_full_width_text_and_compatibility_warning(self):
        for length in (0, 31, 32, 33, 63, 64, 65):
            with self.subTest(length=length):
                values = {field: field[0].upper() * length for field in FIELDS}
                image = self.pack(
                    "".join(f"{key}={value}\n" for key, value in values.items()),
                    flags=("--full-width-text",),
                )
                self.assert_fields(image, values, full_width=True)
                self.assertEqual(
                    self.log.count(b"older bootloaders/tools"),
                    sum(length >= size for _, size in FIELDS.values()),
                )
                self.assertEqual(
                    self.log.count(b"truncated to"),
                    sum(length > size for _, size in FIELDS.values()),
                )
                self.assertEqual(image[512:], PAYLOAD)

    def test_flag_after_filenames(self):
        image = self.pack("author=" + "A" * 32 + "\n",
                          tail_flags=("--full-width-text",))
        self.assert_fields(image, {"author": "A" * 32}, full_width=True)
        self.assertIn(b"older bootloaders/tools", self.log)

    def test_patch_shorter_and_empty_values(self):
        old = {field: "ABCDEFGHIJ" for field in FIELDS}
        self.pack(
            "".join(f"{key}={value}\n" for key, value in old.items()),
            output="original.uze",
        )
        for value in ("XY", ""):
            with self.subTest(value=value):
                values = {field: value for field in FIELDS}
                image = self.pack(
                    "".join(f"{key}={text}\n" for key, text in values.items()),
                    source="original.uze",
                )
                self.assert_fields(image, values)
                self.assertEqual(image[512:], PAYLOAD)

    def test_case_insensitive_patch_and_extract_extensions(self):
        for uze_ext in ("uze", "UZE", "UzE"):
            for hex_ext in ("hex", "HEX", "HeX"):
                with self.subTest(uze=uze_ext, hex=hex_ext):
                    source = "original." + uze_ext
                    self.pack("name=Original\n", output=source)
                    patched = self.pack("name=Updated\n", source=source,
                                        output="patched." + uze_ext)
                    self.assert_fields(patched, {"name": "Updated"})
                    self.assertEqual(patched[512:], PAYLOAD)
                    extracted = "extracted." + hex_ext
                    self.invoke(source, extracted, "extracted.properties")
                    repacked = self.pack("name=Repacked\n", source=extracted)
                    self.assertEqual(repacked[512:], PAYLOAD)

    def test_extension_like_directory_and_earlier_suffix(self):
        folder = self.root / "assets.uze.hex"
        folder.mkdir()
        (folder / "input.hex").write_bytes((self.root / "input.hex").read_bytes())
        packed = self.pack("name=Original\n", source="assets.uze.hex/input.hex",
                           output="original.uze")
        self.assertEqual(packed[512:], PAYLOAD)
        for output in ("patched.hex.uze", "assets.uze.hex/patched.uze"):
            with self.subTest(output=output):
                patched = self.pack("name=Updated\n", source="original.uze",
                                    output=output)
                self.assert_fields(patched, {"name": "Updated"})
                self.assertEqual(patched[512:], PAYLOAD)

    def test_partial_patch_of_full_width_header(self):
        values = {
            field: field[0].upper() * size for field, (_, size) in FIELDS.items()
        }
        self.pack(
            "".join(f"{key}={value}\n" for key, value in values.items()),
            output="original.uze", flags=("--full-width-text",),
        )
        for flags in ((), ("--full-width-text",)):
            with self.subTest(flags=flags):
                image = self.pack("author=XY\n", source="original.uze", flags=flags)
                self.assert_fields(
                    image, dict(values, author="XY"), full_width=bool(flags)
                )
                self.assertEqual(image[512:], PAYLOAD)
                self.assertEqual(
                    self.log.count(b"older bootloaders/tools"), 2 if flags else 0
                )

    def test_extract_full_width_fields_without_reading_neighbors(self):
        values = {
            field: field[0].upper() * size for field, (_, size) in FIELDS.items()
        }
        self.pack(
            "icon=icon.raw\n"
            + "".join(f"{key}={value}\n" for key, value in values.items()),
            flags=("--full-width-text",),
        )
        self.assertIn(b"Game Name: " + b"N" * 32 + b"\n", self.log)
        self.assertIn(b"Author: " + b"A" * 32 + b"\n", self.log)
        self.invoke("output.uze", "extracted.hex", "extracted.properties")
        properties = dict(
            line.split("=", 1)
            for line in (self.root / "extracted.properties").read_text().splitlines()
        )
        self.assertEqual(properties["name"], values["name"])
        self.assertEqual(properties["author"], values["author"])
        self.assertEqual(properties["description"], values["desc"])

    def test_duplicate_properties_clear_previous_value(self):
        image = self.pack(
            "".join(f"{field}=ABCDEFGHIJ\n{field}=XY\n" for field in FIELDS)
        )
        self.assert_fields(image, {field: "XY" for field in FIELDS})

    def test_control_characters_end_text(self):
        image = self.pack(
            "name=Name\tignored\nauthor=Author\r\ndesc=Description\x01ignored\n"
        )
        self.assert_fields(
            image, {"name": "Name", "author": "Author", "desc": "Description"}
        )

    def test_metadata_does_not_change_icon_or_appended_data(self):
        values = {field: "X" * 90 for field in FIELDS}
        for flags in ((), ("--full-width-text",)):
            with self.subTest(flags=flags):
                image = self.pack(
                    "icon=icon.raw\ndependency=data.bin\n"
                    + "".join(f"{key}={value}\n" for key, value in values.items()),
                    flags=flags,
                )
                self.assert_fields(image, values, full_width=bool(flags))
                self.assertEqual(image[78:334], ICON)
                self.assertEqual(image[512:768], PAYLOAD)
                self.assertEqual(image[768:61952], b"\xff" * (61952 - 768))
                self.assertEqual(image[61952:], DEPENDENCY)

    def test_pack_extract_repack_is_byte_identical(self):
        # Cross multiple streaming-buffer boundaries, including a short tail.
        dependency = bytes(range(256)) * 257 + b"dependency tail"
        (self.root / "data.bin").write_bytes(dependency)
        for flags in ((), ("--full-width-text",)):
            with self.subTest(flags=flags):
                original = self.pack(
                    "name=" + "N" * 32 + "\nauthor=" + "A" * 32
                    + "\ndesc=" + "D" * 64
                    + "\nyear=2026\nspiram=64\nesp8266=default\nmouse=support\n"
                    "sd=fast\ninterlace=weave\nareaweight=1\njamma=rotate90\n"
                    "icon=icon.raw\ndependency=data.bin\n",
                    flags=flags,
                )
                self.invoke("output.uze", "extracted.hex", "extracted.properties",
                            "extracted.dat", "extracted.raw")
                self.assertEqual((self.root / "extracted.dat").read_bytes(), dependency)
                self.assertEqual((self.root / "extracted.raw").read_bytes(), ICON_RGB)
                self.invoke(*flags, "extracted.hex", "repacked.uze",
                            "extracted.properties")
                repacked = (self.root / "repacked.uze").read_bytes()
                self.assertEqual(repacked[:512], original[:512], "header changed")
                self.assertEqual(repacked[512:], original[512:], "payload changed")

    def test_patch_preserves_existing_dependency(self):
        original = self.pack(
            "name=Original\nauthor=ABCDEFGHIJ\ndesc=Description\nyear=2026\n"
            "icon=icon.raw\ndependency=data.bin\n",
            output="original.uze",
        )
        patched = self.pack("author=XY\n", source="original.uze")
        expected = bytearray(original)
        expected[46:78] = b"XY".ljust(32, b"\0")
        self.assertEqual(patched, expected)

    def test_video_hints_preserve_each_other_and_payload(self):
        for interlace, bits in (("off", 0), ("field", 1), ("weave", 3)):
            for area in (0, 1):
                for reverse in (False, True):
                    with self.subTest(interlace=interlace, area=area, reverse=reverse):
                        lines = [f"interlace={interlace}", f"areaweight={area}"]
                        if reverse:
                            lines.reverse()
                        image = self.pack("\n".join(lines) + "\n")
                        self.assertEqual(image[0x19c], bits | area * 4)
                        self.assertEqual(image[512:], PAYLOAD)
        image = bytearray(self.pack("interlace=weave\nareaweight=1\ndependency=data.bin\n"))
        image[0x19c] |= 0x80
        (self.root / "original.uze").write_bytes(image)
        patched = self.pack("areaweight=0\n", source="original.uze")
        image[0x19c] &= ~4
        self.assertEqual(patched, image)
        self.assertEqual(self.pack("name=No hint\n")[0x19c], 0)

    def test_invalid_areaweight_is_rejected(self):
        for value in ("", "2", "-1", "on", "1junk", "01"):
            with self.subTest(value=value):
                (self.root / "info.properties").write_text(f"areaweight={value}\n")
                result = subprocess.run([str(PACKROM), "input.hex", "bad.uze", "info.properties"],
                                        cwd=self.root, capture_output=True)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(b"requires 0 or 1", result.stderr)


if __name__ == "__main__":
    unittest.main()
