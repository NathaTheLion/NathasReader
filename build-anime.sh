#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
root="$PWD/.lionden"
mkdir -p "$root"
fetch() {
  local name="$1" repo="$2" rev="$3"
  local archive="$root/$name-$rev.tar.gz"
  if [[ ! -s "$archive" ]]; then
    curl -fsSL --retry 3 "https://codeload.github.com/$repo/tar.gz/$rev" -o "$archive.part"
    mv "$archive.part" "$archive"
  fi
  mkdir -p "$root/$name"
  tar -xzf "$archive" --strip-components=1 -C "$root/$name"
}
fetch ani3ds affemitwaffe091/ani3ds e037ae1e366cc69cb26f0890488bf260061e960c
fetch ffmpeg FFmpeg/FFmpeg aea5ffd1d2d6d67f2557e38e9e7746b850f8f4bc
export FFMPEG_SRC="$root/ffmpeg" FFMPEG_OUT="$root/ffmpeg-arm"
export JOBS="${JOBS:-4}"
if [[ ! -s "$FFMPEG_OUT/lib/libavformat.a" || ! -f "$root/ffmpeg.done" ]]; then
  bash "$root/ani3ds/deps/build-ffmpeg.sh"
  touch "$root/ffmpeg.done"
fi
# LionDen releases its launcher graphics before calling the Ani3DS module.
# Preserve the player's native initialization and shutdown sequence.
cd "$root/ani3ds"
python3 ../../scripts/patch_ani3ds.py
grep -q '^int lionden_anime_main(' src/main3ds.c
make -j"$JOBS" -f Makefile -f - FFMPEG="$FFMPEG_OUT" lionden-module <<'MAKE'
lionden-module: $(OBJ)
	$(PREFIX)ar rcs ../libanime.a $(OBJ)
MAKE
"${DEVKITARM}/bin/arm-none-eabi-nm" -g --defined-only ../libanime.a > ../symbols.txt
grep -q ' T lionden_anime_main$' ../symbols.txt
if grep -E ' [TDB] (main|__stacksize__)$' ../symbols.txt; then exit 1; fi
