# Cover decoders

Source subsets and licenses for local compilation. No network downloads at build time.

- libwebp 1.6.0, generic C decoder. https://storage.googleapis.com/downloads.webmproject.org/releases/webp/libwebp-1.6.0.tar.gz
- libavif 1.3.0 with its reduced libyuv. https://github.com/AOMediaCodec/libavif/tree/v1.3.0 . The conversion routine in avif/src/reformat.c uses only the upstream serial path to avoid POSIX threads.
- libaom 3.13.1. https://storage.googleapis.com/aom-releases/libaom-3.13.1.tar.gz . Generated generic C configuration from the flags listed in aom/config/aom_config.c, without fexcept and pthread headers. Decoder only, 8 bit, no threading. Source list in sources.mk.
- License texts are under webp, avif, libyuv and aom. Keep the corresponding notices for redistribution. The menu font masks use DM Sans and Barlow Condensed under the OFL texts in LICENSES.
