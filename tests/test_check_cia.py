import struct
import unittest

from check_cia import verify


def cia_fixture(include_mvd):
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
    return data


class CiaDependencyTest(unittest.TestCase):
    def test_present(self):
        verify(cia_fixture(True))

    def test_absent(self):
        with self.assertRaisesRegex(ValueError, "missing New 3DS MVD"):
            verify(cia_fixture(False))


if __name__ == "__main__":
    unittest.main()
