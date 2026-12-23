import hashlib
import tempfile
import unittest
from pathlib import Path
import struct
from scripts.release_version import encode, decode, next_version, manifest
from test_check_cia import cia_fixture


class ReleaseTest(unittest.TestCase):
    def test_increasing(self):
        self.assertEqual(next_version("0.4.3", ["lionden-v0.4.2"]), "0.4.3")
        self.assertEqual(next_version("0.4.3", ["lionden-v0.4.3", "lionden-v0.4.4-fix1"]), "0.4.5")
        self.assertEqual(next_version("0.4.3", ["lionden-v0.4.15"]), "0.5.0")
        self.assertEqual(next_version("0.4.3", ["unrelated"]), "0.4.3")
        self.assertEqual(decode(encode("63.63.15")), "63.63.15")
        with self.assertRaises(ValueError):
            next_version("0.4.3", ["lionden-v63.63.15"])
        for invalid in ("0.4.16", "0.64.0", "0.04.3", "x", "0.4.3.1"):
            with self.assertRaises(ValueError):
                encode(invalid)

    def test_manifest(self):
        data = cia_fixture(True)
        data.extend(bytes(0x4000-len(data)))
        struct.pack_into(">H", data, 0x2040+0x140+0x9c, encode("0.4.3"))
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder)/"LionDen.cia"
            path.write_bytes(data)
            self.assertEqual(manifest("0.4.3", path),
                             f"LIONDEN_UPDATE_V1\n0.4.3\n000400000F7B1900\n{len(data)}\n{hashlib.sha256(data).hexdigest()}\n")
            with self.assertRaisesRegex(ValueError, "version"):
                manifest("0.4.4", path)


if __name__ == "__main__":
    unittest.main()
