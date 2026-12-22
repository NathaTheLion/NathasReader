#include <3ds/types.h>

// libctru moves the main thread onto a heap-backed stack, independently of
// the CIA exheader's StackSize. Its 32 KiB default cannot hold the EPUB parser
// (~20 KiB) plus FreeType's CFF glyph interpreter (~16 KiB) and their callers.
// The embedded ani3ds player requires a 2 MiB main stack.
extern "C" {
u32 __stacksize__ = 2u * 1024u * 1024u;
}
