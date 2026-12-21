package mu.alma.gtasa.port;

import java.io.BufferedInputStream;
import java.io.EOFException;
import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;

/**
 * EOL (65) P02: Streaming, bounds-checked GGUF v2/v3 header validator.
 * Reads only the header and bounded metadata entries (never loads a multi-GB model into a byte array).
 * Pure Java for host unit tests.
 */
final class GgufHeaderValidator {
    static final int GGUF_MAGIC = 0x46554747; // "GGUF" little-endian
    static final int MAX_VERSION = 3;
    static final int MIN_VERSION = 2;
    static final long MAX_TENSORS = 100_000L;
    static final long MAX_KV_PAIRS = 100_000L;
    static final long MAX_STRING_LEN = 65_536L;
    static final long MAX_ARRAY_LEN = 1_048_576L;
    static final int MAX_SCAN_KV = 512;

    // GGUF metadata value types
    private static final int TYPE_UINT8 = 0;
    private static final int TYPE_INT8 = 1;
    private static final int TYPE_UINT16 = 2;
    private static final int TYPE_INT16 = 3;
    private static final int TYPE_UINT32 = 4;
    private static final int TYPE_INT32 = 5;
    private static final int TYPE_FLOAT32 = 6;
    private static final int TYPE_BOOL = 7;
    private static final int TYPE_STRING = 8;
    private static final int TYPE_ARRAY = 9;
    private static final int TYPE_UINT64 = 10;
    private static final int TYPE_INT64 = 11;
    private static final int TYPE_FLOAT64 = 12;

    static final class Info {
        final boolean valid;
        final int version;
        final long tensorCount;
        final long kvCount;
        final String architecture;
        final String name;
        final String error;

        private Info(boolean valid, int version, long tensorCount, long kvCount,
                     String architecture, String name, String error) {
            this.valid = valid;
            this.version = version;
            this.tensorCount = tensorCount;
            this.kvCount = kvCount;
            this.architecture = architecture == null ? "" : architecture;
            this.name = name == null ? "" : name;
            this.error = error == null ? "" : error;
        }

        static Info ok(int version, long tensorCount, long kvCount, String arch, String name) {
            return new Info(true, version, tensorCount, kvCount, arch, name, "");
        }

        static Info fail(String error) {
            return new Info(false, 0, 0L, 0L, "", "", error);
        }
    }

    private GgufHeaderValidator() {
    }

    static Info validate(File file, String expectedArch) {
        if (file == null || !file.isFile()) {
            return Info.fail("File model tidak ditemukan");
        }
        long fileLen = file.length();
        if (fileLen < 24L) {
            return Info.fail("File terlalu kecil untuk header GGUF");
        }
        try (InputStream raw = new BufferedInputStream(new FileInputStream(file), 32 * 1024)) {
            return parse(raw, fileLen, expectedArch);
        } catch (IOException | SecurityException e) {
            return Info.fail("Gagal membaca header GGUF: " + e.getMessage());
        }
    }

    static Info parse(InputStream in, long totalBytes, String expectedArch) {
        if (in == null || totalBytes < 24L) {
            return Info.fail("Ukuran file tidak valid untuk GGUF");
        }
        CountingStream cs = new CountingStream(in, totalBytes);
        try {
            int magic = cs.readIntLE();
            if (magic != GGUF_MAGIC) {
                return Info.fail("Magic GGUF tidak cocok (bukan file GGUF asli)");
            }
            int version = cs.readIntLE();
            if (version < MIN_VERSION || version > MAX_VERSION) {
                return Info.fail("Versi GGUF tidak didukung: " + version);
            }
            long tensorCount = cs.readLongLE();
            long kvCount = cs.readLongLE();
            if (tensorCount <= 0L || tensorCount > MAX_TENSORS) {
                return Info.fail("Jumlah tensor GGUF tidak wajar: " + tensorCount);
            }
            if (kvCount < 0L || kvCount > MAX_KV_PAIRS) {
                return Info.fail("Jumlah metadata GGUF tidak wajar: " + kvCount);
            }

            String arch = "";
            String name = "";
            long toScan = Math.min(kvCount, MAX_SCAN_KV);
            for (long i = 0; i < toScan; i++) {
                String key = cs.readGgufString(MAX_STRING_LEN);
                int type = cs.readIntLE();
                if ("general.architecture".equals(key)) {
                    if (type != TYPE_STRING) {
                        return Info.fail("Tipe general.architecture bukan string");
                    }
                    arch = cs.readGgufString(256L);
                } else if ("general.name".equals(key) && type == TYPE_STRING) {
                    name = cs.readGgufString(1024L);
                } else {
                    skipValue(cs, type, 0);
                }
                if (!arch.isEmpty() && !name.isEmpty()) {
                    break;
                }
            }
            if (cs.position >= totalBytes) {
                return Info.fail("File GGUF terpotong di area header/metadata");
            }
            if (arch.isEmpty()) {
                return Info.fail("Metadata general.architecture tidak ditemukan");
            }
            if (expectedArch != null && !expectedArch.isEmpty() && !expectedArch.equalsIgnoreCase(arch)) {
                return Info.fail("Arsitektur model '" + arch + "' tidak cocok (diharapkan '" + expectedArch + "')");
            }
            return Info.ok(version, tensorCount, kvCount, arch, name);
        } catch (EOFException e) {
            return Info.fail("File GGUF terpotong sebelum header selesai");
        } catch (IOException e) {
            return Info.fail("Header GGUF tidak valid: " + e.getMessage());
        }
    }

    private static void skipValue(CountingStream cs, int type, int depth) throws IOException {
        if (depth > 4) {
            throw new IOException("Kedalaman array GGUF berlebihan");
        }
        switch (type) {
            case TYPE_UINT8:
            case TYPE_INT8:
            case TYPE_BOOL:
                cs.skipExact(1L);
                break;
            case TYPE_UINT16:
            case TYPE_INT16:
                cs.skipExact(2L);
                break;
            case TYPE_UINT32:
            case TYPE_INT32:
            case TYPE_FLOAT32:
                cs.skipExact(4L);
                break;
            case TYPE_UINT64:
            case TYPE_INT64:
            case TYPE_FLOAT64:
                cs.skipExact(8L);
                break;
            case TYPE_STRING: {
                long len = cs.readLongLE();
                if (len < 0L || len > MAX_STRING_LEN) {
                    throw new IOException("Panjang string metadata tidak wajar: " + len);
                }
                cs.skipExact(len);
                break;
            }
            case TYPE_ARRAY: {
                int elemType = cs.readIntLE();
                long count = cs.readLongLE();
                if (count < 0L || count > MAX_ARRAY_LEN) {
                    throw new IOException("Panjang array metadata tidak wajar: " + count);
                }
                long fixed = fixedSize(elemType);
                if (fixed > 0L) {
                    if (count > Long.MAX_VALUE / fixed) {
                        throw new IOException("Overflow ukuran array metadata");
                    }
                    cs.skipExact(count * fixed);
                } else {
                    for (long i = 0; i < count; i++) {
                        skipValue(cs, elemType, depth + 1);
                    }
                }
                break;
            }
            default:
                throw new IOException("Tipe metadata GGUF tidak dikenal: " + type);
        }
    }

    private static long fixedSize(int type) {
        switch (type) {
            case TYPE_UINT8:
            case TYPE_INT8:
            case TYPE_BOOL:
                return 1L;
            case TYPE_UINT16:
            case TYPE_INT16:
                return 2L;
            case TYPE_UINT32:
            case TYPE_INT32:
            case TYPE_FLOAT32:
                return 4L;
            case TYPE_UINT64:
            case TYPE_INT64:
            case TYPE_FLOAT64:
                return 8L;
            default:
                return -1L;
        }
    }

    private static final class CountingStream {
        private final InputStream in;
        private final long limit;
        private final byte[] scratch = new byte[8];
        long position;

        CountingStream(InputStream in, long limit) {
            this.in = in;
            this.limit = limit;
        }

        private void readExact(byte[] buf, int off, int len) throws IOException {
            if (len < 0 || position > limit - len) {
                throw new EOFException("Melewati batas file");
            }
            int done = 0;
            while (done < len) {
                int n = in.read(buf, off + done, len - done);
                if (n <= 0) {
                    throw new EOFException("EOF tidak terduga");
                }
                done += n;
            }
            position += len;
        }

        void skipExact(long n) throws IOException {
            if (n < 0L || position > limit - n) {
                throw new EOFException("Skip melewati batas file");
            }
            long left = n;
            while (left > 0L) {
                long s = in.skip(left);
                if (s > 0L) {
                    left -= s;
                    position += s;
                } else {
                    int b = in.read();
                    if (b < 0) {
                        throw new EOFException("EOF saat skip");
                    }
                    left--;
                    position++;
                }
            }
        }

        int readIntLE() throws IOException {
            readExact(scratch, 0, 4);
            return (scratch[0] & 0xFF)
                    | ((scratch[1] & 0xFF) << 8)
                    | ((scratch[2] & 0xFF) << 16)
                    | ((scratch[3] & 0xFF) << 24);
        }

        long readLongLE() throws IOException {
            readExact(scratch, 0, 8);
            long lo = (scratch[0] & 0xFFL)
                    | ((scratch[1] & 0xFFL) << 8)
                    | ((scratch[2] & 0xFFL) << 16)
                    | ((scratch[3] & 0xFFL) << 24);
            long hi = (scratch[4] & 0xFFL)
                    | ((scratch[5] & 0xFFL) << 8)
                    | ((scratch[6] & 0xFFL) << 16)
                    | ((scratch[7] & 0xFFL) << 24);
            return lo | (hi << 32);
        }

        String readGgufString(long maxLen) throws IOException {
            long len = readLongLE();
            if (len < 0L || len > maxLen || len > Integer.MAX_VALUE) {
                throw new IOException("Panjang string GGUF tidak wajar: " + len);
            }
            byte[] buf = new byte[(int) len];
            readExact(buf, 0, buf.length);
            return new String(buf, StandardCharsets.UTF_8);
        }
    }
}
