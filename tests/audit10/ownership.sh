#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
g++ -D__3DS__ -std=c++11 -O1 -ffunction-sections -fdata-sections -Wl,--gc-sections -Itests/audit12 -Iinclude -Ithird_party/minizip/include -Ithird_party/stb tests/audit10/ownership.cpp tests/audit03/stb.cpp -pthread -lcurl ${CXXFLAGS:-} -o "$d/test"
img="$PWD/tests/audit10/bands.jpg"
cd "$d"
mkdir -p sdmc:/3ds/manga3ds/{cache,book}
./test "$img"
