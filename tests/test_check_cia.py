import struct
import unittest

from check_cia import verify


def cia_fixture(include_mvd, kernel_version=0x022C):
    # Minimal synthetic header fixture. No genuine console code or assets.
    start = 0x2040
    tmd = 0x200
    ncch = start + tmd
    size = 0xA00
    data = bytearray(ncch + size)
    struct.pack_into("<IHHIIIIQ", data, 0, 0x2020, 0, 0, 0, 0, tmd, 0, size)
    struct.pack_into(">I", data, start, 0x10004)
    tid = bytes.fromhex("000400000F7B1900")
    data[start + 0x140 + 76:start + 0x140 + 84] = tid
    data[ncch + 256:ncch + 260] = b"NCCH"
    data[ncch + 280:ncch + 288] = tid[::-1]
    if include_mvd:
        struct.pack_into("<Q", data, ncch + 0x200 + 0x40, 0x0004013020004102)
    caps_offset = ncch + 0x200 + 0x370
    struct.pack_into("<28I", data, caps_offset, *([0xFFFFFFFF] * 28))
    if kernel_version is not None:
        struct.pack_into("<I", data, caps_offset + 4 * 3, 0xFC000000 | kernel_version)
    return data


class CiaDependencyTest(unittest.TestCase):
    def test_present(self):
        verify(cia_fixture(True))

    def test_absent(self):
        with self.assertRaisesRegex(ValueError, "missing New 3DS MVD"):
            verify(cia_fixture(False))

    def test_legacy_kernel(self):
        with self.assertRaisesRegex(ValueError, "requires kernel release 2.44"):
            verify(cia_fixture(True, 0x0221))

    def test_missing_kernel_release(self):
        with self.assertRaisesRegex(ValueError, "requires kernel release 2.44"):
            verify(cia_fixture(True, None))

    def test_newer_kernel(self):
        verify(cia_fixture(True, 0x022D))


if __name__ == "__main__":
    unittest.main()
