#!/bin/bash
set -eu
cd "$(dirname "$0")/../.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
gcc -c third_party/minizip/zip.c -Ithird_party/minizip -o "$d/zip.o"
gcc -c third_party/minizip/ioapi.c -Ithird_party/minizip -o "$d/io.o"
g++ -std=c++11 -O1 -ffunction-sections -fdata-sections -Wl,--gc-sections -Itests/audit09 -Iinclude -Ithird_party/minizip/include -Ithird_party/stb tests/audit10/preview.cpp tests/audit03/stb.cpp "$d/zip.o" "$d/io.o" -lz -lcurl -o "$d/p"
dest="$PWD/Manga3DS_AUDIT10_preview.gif"
cd "$d"
./p
for f in boot*.ppm; do convert "$f" -size 320x240 xc:black -background '#222229' -gravity center -append +repage "${f%.ppm}.png"; done
convert top.ppm bottom.ppm -background '#222229' -gravity center -append +repage menu.png
convert -delay 4 boot*.png -delay 360 menu.png -loop 0 -layers Optimize "$dest"
