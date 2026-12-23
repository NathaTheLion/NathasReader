#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-or-later

set -eu

ROOT="$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)"
MUPDF_DIR="$ROOT/third_party/mupdf"
OUT_DIR="$MUPDF_DIR/build/3ds-minimal"
MAKE_BIN="${MAKE:-make}"
: "${DEVKITPRO:=/opt/devkitpro}"
: "${DEVKITARM:=$DEVKITPRO/devkitARM}"
PORTLIBS="$DEVKITPRO/portlibs/3ds"

CC_BIN="$DEVKITARM/bin/arm-none-eabi-gcc"
CXX_BIN="$DEVKITARM/bin/arm-none-eabi-g++"
AR_BIN="$DEVKITARM/bin/arm-none-eabi-ar"
RANLIB_BIN="$DEVKITARM/bin/arm-none-eabi-ranlib"

cd "$MUPDF_DIR"

"$MAKE_BIN" \
  build=release \
  OUT=build/3ds-minimal \
  minimal3ds=yes \
  shared=no \
  threading=no \
  HAVE_PTHREAD=no \
  HAVE_GLUT=no \
  HAVE_OBJCOPY=no \
  html=no \
  xps=yes \
  svg=no \
  mujs=no \
  brotli=no \
  extract=no \
  barcode=no \
  tofu=yes \
  tofu_cjk=yes \
  clean >/dev/null 2>&1

# Unset MAKEFLAGS so the outer make's -jN does not propagate into the mupdf
# sub-make and cause directory creation race conditions (e.g. libjpeg).
unset MAKEFLAGS

# Anime uses the devkitPro libturbojpeg archive, which also supplies libjpeg's
# standard API. MuPDF must use the same headers and allocator instead of
# building its vendored JPEG implementation and custom jmemcust allocator.
"$MAKE_BIN" \
  build=release \
  OUT=build/3ds-minimal \
  minimal3ds=yes \
  libs \
  shared=no \
  threading=no \
  HAVE_PTHREAD=no \
  HAVE_GLUT=no \
  HAVE_OBJCOPY=no \
  html=no \
  xps=yes \
  svg=no \
  mujs=no \
  brotli=no \
  extract=no \
  barcode=no \
  tofu=yes \
  tofu_cjk=yes \
  USE_SYSTEM_LIBJPEG=yes \
  SYS_LIBJPEG_CFLAGS="-I$PORTLIBS/include" \
  SYS_LIBJPEG_LIBS="-L$PORTLIBS/lib -lturbojpeg" \
  CC="$CC_BIN" \
  CXX="$CXX_BIN" \
  AR="$AR_BIN" \
  RANLIB="$RANLIB_BIN" \
  XCFLAGS="-D__3DS__ -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -mword-relocations -O2 -ffunction-sections -fdata-sections -DFZ_ENABLE_ICC=0 -DFZ_ENABLE_JPX=0 -w" \
  XLIBS="-lm"

test -f "$OUT_DIR/libmupdf.a"
test -f "$OUT_DIR/libmupdf-third.a"
