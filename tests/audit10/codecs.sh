#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
out=${CODEC_OUT:-$d/obj}
make -s -j4 -C third_party/covers OUT="$out" EXTRA="-U__SSE2__ -U__SSE4_1__"
g++ -std=c++11 -O1 -DM3_COVER_CODECS -Iinclude -Ithird_party/stb -Ithird_party/covers/webp -Ithird_party/covers/avif/include tests/audit10/codecs.cpp tests/audit03/stb.cpp "$out/libcovers.a" -o "$d/verify"
"$d/verify" tests/audit10/bands.*
