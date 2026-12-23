"""Allocate an increasing 3DS title version, and generate the update manifest."""
import hashlib
import os
from pathlib import Path
import re
import subprocess
import sys

HEADER = Path("include/app/version.h")
TAG = re.compile(r"lionden-v(\d+\.\d+\.\d+)(?:-fix\d+)?")
LIMIT = 256 * 1024 * 1024


def encode(text):
    if not re.fullmatch(r"(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)", text):
        raise ValueError(f"Invalid version {text}")
    a, b, c = map(int, text.split("."))
    if a > 63 or b > 63 or c > 15:
        raise ValueError(f"Version exceeds CIA version field: {text}")
    return (a << 10) | (b << 4) | c


def decode(number):
    if not 0 <= number <= 65535:
        raise ValueError("CIA version range exhausted")
    return f"{number >> 10}.{(number >> 4) & 63}.{number & 15}"


def next_version(floor, tags):
    used = [encode(m.group(1)) for t in tags if (m := TAG.fullmatch(t))]
    return decode(max(encode(floor), max(used, default=-1) + 1))


def allocate():
    source = HEADER.read_text()
    floor = re.search(r'^#define VERSION "([^"]+)"', source, re.M).group(1)
    tags = subprocess.check_output(["git", "tag", "--list", "lionden-v*"], text=True).splitlines()
    version = next_version(floor, tags)
    HEADER.write_text(f'#define VERSION "{version}"\n#define RELEASE_NOTES_SHORT "Lion\'s Den {version}"\n')
    with open(os.environ["GITHUB_OUTPUT"], "a") as out:
        out.write(f"version={version}\ntag=lionden-v{version}\n")
    print(f"Building Lion's Den {version}")


def manifest(version, cia):
    from check_cia import verify
    number = encode(version)
    data = cia.read_bytes()
    if not 0x3000 <= len(data) <= LIMIT:
        raise ValueError("CIA size is outside updater limits")
    verify(data, expected_version=number)
    return f"LIONDEN_UPDATE_V1\n{version}\n000400000F7B1900\n{len(data)}\n{hashlib.sha256(data).hexdigest()}\n"


if __name__ == "__main__":
    if sys.argv[1:] == ["allocate"]:
        allocate()
    elif len(sys.argv) == 3 and sys.argv[1] == "manifest":
        # Allow importing the existing CIA validator from the repository root.
        sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
        Path("LionDen-update.txt").write_bytes(manifest(sys.argv[2], Path("LionDen.cia")).encode("ascii"))
    else:
        raise SystemExit("usage: release_version.py allocate | manifest VERSION")
