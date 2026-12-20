# minizip 1.1

Vendored from the zlib contrib/minizip 1.1 sources already present in
`third_party/mupdf/thirdparty/zlib/contrib/minizip/` (zlib license, see the
copyright notices in each source file). `zip.c`, `unzip.c` and `ioapi.c` are
compiled directly into Manga3DS so the 3DS build does not require a missing
`3ds-minizip` portlib package. `include/minizip/*.h` only forwards to the
headers in this directory.

Local change: `ioapi.c` defines `IOAPI_NO_64` under `__3DS__` because
devkitARM/newlib does not provide the glibc `fopen64`/`ftello64`/`fseeko64`
aliases; it uses `fopen`/`ftello`/`fseeko` instead (verified with
`arm-none-eabi-gcc -fsyntax-only`).
