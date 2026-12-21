package mu.alma.gtasa.port;

import java.io.File;
import java.nio.ByteBuffer;
import java.nio.charset.CharacterCodingException;
import java.nio.charset.CodingErrorAction;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

/**
 * v1.1.0 (55) P06: what the installer needs from an archive. The APK's is {@link Native} (libgtaind_archive.so:
 * ZIP, RAR, RAR5, 7z); the host suites give their own. Nothing here writes outside the files the installer names.
 */
interface ModArchive {

    int FILE = 0, DIR = 1, LINK = 2, OTHER = 3;

    final class Entry {
        final int index;
        final String name;       // the stored path; null when it is not valid UTF-8
        final int type;
        final long size;         // -1: not declared
        final boolean encrypted;

        Entry(int index, String name, int type, long size, boolean encrypted) {
            this.index = index;
            this.name = name;
            this.type = type;
            this.size = size;
            this.encrypted = encrypted;
        }
    }

    final class Listing {
        final String error;      // null when read; else mod_archive's code: format, password, method, corrupt, ...
        final String format;
        final List<Entry> entries;

        Listing(String error, String format, List<Entry> entries) {
            this.error = error;
            this.format = format;
            this.entries = Collections.unmodifiableList(entries);
        }
    }

    Listing list(File archive);

    /** destinations[i] receives indexes[i], created new; null when done, else the error code */
    String extract(File archive, int[] indexes, File[] destinations, long maxEntryBytes, long maxTotalBytes);

    /** one entry whole into memory, or null */
    byte[] read(File archive, int index, int max);

    void cancel(boolean on);

    long progress();

    /** the Indonesian line the installer shows for an error code */
    static String explain(String code) {
        if (code == null)
            return "";
        switch (code) {
            case "open": return "arsip tidak bisa dibuka";
            case "format": return "bukan arsip ZIP, RAR atau 7Z (atau jenisnya tidak didukung)";
            case "corrupt": return "arsip rusak atau tidak lengkap";
            case "password": return "arsip berpassword: belum didukung, ekstrak dulu di PC lalu pasang ulang";
            case "method": return "metode kompresi tidak didukung build ini (mis. BZip2, Deflate64)";
            case "multivolume": return "arsip terpecah (part1/part2): gabungkan dulu menjadi satu arsip";
            case "too_many_entries": return "isi arsip terlalu banyak";
            case "too_large": return "isi arsip melebihi batas ukuran";
            case "size_mismatch": return "ukuran isi arsip tidak sesuai catatannya (arsip rusak)";
            case "bad_request": return "permintaan ekstraksi tidak valid";
            case "write": return "file tujuan tidak bisa ditulis";
            case "cancelled": return "dibatalkan";
            case "unavailable": return "pembaca arsip tidak tersedia di perangkat ini";
            default: return "gagal (" + code + ")";
        }
    }

    /** libgtaind_archive.so through {@link ModArchiveNative} */
    final class Native implements ModArchive {
        @Override
        public Listing list(File archive) {
            if (!ModArchiveNative.available())
                return new Listing("unavailable", "", new ArrayList<Entry>());
            return parseListing(ModArchiveNative.list(archive.getAbsolutePath(), 0));
        }

        @Override
        public String extract(File archive, int[] indexes, File[] destinations, long maxEntryBytes,
                long maxTotalBytes) {
            if (!ModArchiveNative.available())
                return "unavailable";
            String[] to = new String[destinations.length];
            for (int i = 0; i < to.length; i++)
                to[i] = destinations[i].getAbsolutePath();
            return parseExtract(ModArchiveNative.extract(archive.getAbsolutePath(), indexes, to, maxEntryBytes,
                    maxTotalBytes));
        }

        @Override
        public byte[] read(File archive, int index, int max) {
            return ModArchiveNative.available() ? ModArchiveNative.read(archive.getAbsolutePath(), index, max)
                    : null;
        }

        @Override
        public void cancel(boolean on) {
            if (ModArchiveNative.available())
                ModArchiveNative.cancel(on);
        }

        @Override
        public long progress() {
            return ModArchiveNative.available() ? ModArchiveNative.progress() : 0;
        }
    }

    /** archive_jni.cpp's list text -> a Listing; anything malformed is an error, never a partial list */
    static Listing parseListing(String text) {
        List<Entry> entries = new ArrayList<Entry>();
        if (text == null)
            return new Listing("corrupt", "", entries);
        String[] lines = text.split("\n");
        String[] head = lines.length > 0 ? lines[0].split("\t", -1) : new String[0];
        if (head.length >= 2 && head[0].equals("err"))
            return new Listing(head[1].isEmpty() ? "corrupt" : head[1], "", entries);
        if (head.length != 2 || !head[0].equals("ok"))
            return new Listing("corrupt", "", entries);
        for (int i = 1; i < lines.length; i++) {
            String[] f = lines[i].split("\t", -1);
            if (f.length != 4)
                return new Listing("corrupt", head[1], new ArrayList<Entry>());
            try {
                int type = Integer.parseInt(f[0]);
                long size = Long.parseLong(f[1]);
                if (type < FILE || type > OTHER || size < -1 || !(f[2].equals("0") || f[2].equals("1")))
                    return new Listing("corrupt", head[1], new ArrayList<Entry>());
                entries.add(new Entry(i - 1, utf8(unhex(f[3])), type, size, f[2].equals("1")));
            } catch (IllegalArgumentException e) {
                return new Listing("corrupt", head[1], new ArrayList<Entry>());
            }
        }
        return new Listing(null, head[1], entries);
    }

    static String parseExtract(String text) {
        if (text != null && text.startsWith("ok\t"))
            return null;
        if (text != null && text.startsWith("err\t")) {
            String[] f = text.split("\t", -1);
            return f.length > 1 && !f[1].isEmpty() ? f[1] : "corrupt";
        }
        return "corrupt";
    }

    static byte[] unhex(String hex) {
        if (hex.length() % 2 != 0)
            throw new IllegalArgumentException("odd hex");
        byte[] out = new byte[hex.length() / 2];
        for (int i = 0; i < out.length; i++) {
            int hi = Character.digit(hex.charAt(2 * i), 16), lo = Character.digit(hex.charAt(2 * i + 1), 16);
            if (hi < 0 || lo < 0)
                throw new IllegalArgumentException("bad hex");
            out[i] = (byte) (hi * 16 + lo);
        }
        return out;
    }

    /** strict UTF-8 (no replacement characters, no NUL); null when the bytes are not that */
    static String utf8(byte[] bytes) {
        for (byte b : bytes)
            if (b == 0)
                return null;
        try {
            return StandardCharsets.UTF_8.newDecoder().onMalformedInput(CodingErrorAction.REPORT)
                    .onUnmappableCharacter(CodingErrorAction.REPORT).decode(ByteBuffer.wrap(bytes)).toString();
        } catch (CharacterCodingException e) {
            return null;
        }
    }
}
