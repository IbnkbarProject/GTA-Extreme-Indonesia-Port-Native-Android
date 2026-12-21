/* v1.1.0 (55) P06: libarchive's platform configuration for the mod installer: libarchive's own hand-built
 * configurations (contrib/android/config), plus liblzma (built in) and zlib (the NDK's system libz; the host
 * suites build the pinned zlib 1.3.2). No iconv, bzip2, zstd, lz4, OpenSSL, xml. */
#ifndef GTAIND_ARCHIVE_CONFIG_H
#define GTAIND_ARCHIVE_CONFIG_H
#if defined(_WIN32)
#include "../../../android/third_party/libarchive/contrib/android/config/windows_host.h"
#else
#include "../../../android/third_party/libarchive/contrib/android/config/android.h"
#endif
#ifndef HAVE_LZMA_H
#define HAVE_LZMA_H 1
#endif
#ifndef HAVE_LIBLZMA
#define HAVE_LIBLZMA 1
#endif
#ifndef HAVE_ZLIB_H
#define HAVE_ZLIB_H 1
#endif
#ifndef HAVE_LIBZ
#define HAVE_LIBZ 1
#endif
#ifndef LZMA_API_STATIC
#define LZMA_API_STATIC 1
#endif
#undef HAVE_BZLIB_H
#undef HAVE_LIBBZ2
#undef HAVE_ICONV
#undef HAVE_ICONV_H
#undef HAVE_LOCALCHARSET_H
#undef HAVE_ZSTD_H
#undef HAVE_LIBZSTD
#undef HAVE_LZ4_H
#undef HAVE_LIBLZ4
#endif
