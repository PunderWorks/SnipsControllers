"""Tests for installer_manifest.py: python3 -m unittest discover -s scripts -p 'test_installer_manifest.py'"""

import json
import os
import tempfile
import unittest

import installer_manifest as im

METADATA = {
    "prog_path": "/p/.pio/build/esp32s3/firmware.elf",
    "extra": {
        "flash_images": [
            {"offset": "0x8000", "path": "/p/.pio/build/esp32s3/partitions.bin"},
            {"offset": "0x0000", "path": "/p/.pio/build/esp32s3/bootloader.bin"},
            {"offset": "0xe000", "path": "/pkg/tools/partitions/boot_app0.bin"},
        ],
        "application_offset": "0x10000",
    },
}


class SemverTest(unittest.TestCase):
    def test_reads_the_header(self):
        text = '#pragma once\n#define FIRMWARE_SEMVER "1.2.3"\n'
        self.assertEqual("1.2.3", im.semver_from_header(text))

    def test_missing_semver(self):
        with self.assertRaises(im.ManifestError):
            im.semver_from_header("#pragma once\n")


class TagTest(unittest.TestCase):
    def test_accepts_with_or_without_v(self):
        im.check_tag("v1.1.0", "1.1.0")
        im.check_tag("1.1.0", "1.1.0")

    def test_rejects_a_mismatch(self):
        with self.assertRaisesRegex(im.ManifestError, "doesn't match"):
            im.check_tag("v1.2.0", "1.1.0")


class FlashSizeTest(unittest.TestCase):
    def test_decodes_the_header(self):
        self.assertEqual(8, im.flash_size_mb(bytes([0xE9, 3, 2, 0x3F])))
        self.assertEqual(16, im.flash_size_mb(bytes([0xE9, 3, 2, 0x4F])))
        self.assertEqual(4, im.flash_size_mb(bytes([0xE9, 3, 2, 0x20])))

    def test_rejects_a_non_image(self):
        with self.assertRaises(im.ManifestError):
            im.flash_size_mb(bytes([0x00, 3, 2, 0x3F]))
        with self.assertRaises(im.ManifestError):
            im.flash_size_mb(b"\xe9")

    def test_rejects_an_unknown_size(self):
        with self.assertRaises(im.ManifestError):
            im.flash_size_mb(bytes([0xE9, 3, 2, 0xF0]))


class FlashPartsTest(unittest.TestCase):
    def test_orders_by_offset_with_the_app_last(self):
        parts = im.flash_parts(METADATA)
        self.assertEqual(
            [("bootloader", "/p/.pio/build/esp32s3/bootloader.bin", 0x0),
             ("partitions", "/p/.pio/build/esp32s3/partitions.bin", 0x8000),
             ("boot_app0", "/pkg/tools/partitions/boot_app0.bin", 0xE000),
             ("firmware", "/p/.pio/build/esp32s3/firmware.bin", 0x10000)],
            parts)

    def test_nvs_is_left_alone(self):
        # NVS is at 0x9000-0xDFFF: no image may start inside it.
        for name, _, offset in im.flash_parts(METADATA):
            self.assertFalse(0x9000 <= offset < 0xE000, name)

    def test_rejects_missing_metadata(self):
        with self.assertRaises(im.ManifestError):
            im.flash_parts({"prog_path": "x.elf", "extra": {}})

    def test_rejects_duplicate_names(self):
        meta = json.loads(json.dumps(METADATA))
        meta["extra"]["flash_images"].append(
            {"offset": "0x20000", "path": "/other/bootloader.bin"})
        with self.assertRaisesRegex(im.ManifestError, "share a name"):
            im.flash_parts(meta)


class ManifestTest(unittest.TestCase):
    def test_lists_versioned_files(self):
        parts = im.flash_parts(METADATA)
        sizes = {"bootloader": 10, "partitions": 20, "boot_app0": 30,
                 "firmware": 40}
        manifest = im.build_manifest("1.1.0", "v1.1.0", "abc1234", "https://r",
                                     8, parts, sizes)
        self.assertTrue(manifest["available"])
        self.assertEqual("1.1.0", manifest["version"])
        self.assertEqual(8, manifest["flashSizeMB"])
        self.assertEqual(
            {"name": "firmware", "file": "1.1.0/firmware.bin",
             "offset": 0x10000, "size": 40},
            manifest["parts"][-1])

    def test_none_writes_an_empty_manifest(self):
        with tempfile.TemporaryDirectory() as out:
            self.assertEqual(0, im.main(["--none", "--out", out]))
            with open(os.path.join(out, "manifest.json")) as f:
                self.assertEqual({"available": False}, json.load(f))


if __name__ == "__main__":
    unittest.main()
