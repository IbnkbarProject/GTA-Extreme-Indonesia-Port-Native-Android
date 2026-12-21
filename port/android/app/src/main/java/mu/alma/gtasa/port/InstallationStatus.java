package mu.alma.gtasa.port;

import java.io.File;

/**
 * v1.1.0 (55) P04: what the Game Library says about a folder, from the files the engine opens (paths.cpp needs
 * models/gta3.img and data/gta.dat; the rest are opened as the game starts). gta_sa.exe is not needed. A mobile
 * edition's data (texdb/, no gta3.img) is a layout this port does not read. Never starts anything: file checks only.
 */
final class InstallationStatus {
    enum Kind { COMPATIBLE, WARNING, MISSING_REQUIRED_FILES, UNSUPPORTED_DATA_LAYOUT, PERMISSION_REQUIRED,
        FOLDER_NOT_FOUND }

    static final String[] REQUIRED = {"models/gta3.img", "data/gta.dat"};
    static final String[] EXPECTED = {"data/default.dat", "anim/ped.ifp", "anim/cuts.img", "text/american.gxt",
            "models/fonts.txd", "audio/config/bankslot.dat"};

    final Kind kind;
    final String detail;

    InstallationStatus(Kind kind, String detail) {
        this.kind = kind;
        this.detail = detail;
    }

    /** readable: the app may read the storage (false: the folder is there, its files cannot be listed). */
    static InstallationStatus check(File dir, boolean readable) {
        if (dir == null || !dir.isDirectory())
            return new InstallationStatus(Kind.FOLDER_NOT_FOUND, "Folder tidak ditemukan");
        String[] list = dir.list();
        if (!readable || list == null)
            return new InstallationStatus(Kind.PERMISSION_REQUIRED, "Izin penyimpanan diperlukan");
        StringBuilder missing = new StringBuilder();
        for (String path : REQUIRED)
            if (!GameFolder.resolve(dir, path).isFile())
                missing.append(missing.length() > 0 ? ", " : "").append(path);
        if (missing.length() > 0) {
            if (GameFolder.resolve(dir, "texdb").isDirectory())
                return new InstallationStatus(Kind.UNSUPPORTED_DATA_LAYOUT,
                        "Data versi mobile (texdb/): port ini membaca data PC");
            return new InstallationStatus(Kind.MISSING_REQUIRED_FILES, "Tidak ada: " + missing);
        }
        StringBuilder absent = new StringBuilder();
        for (String path : EXPECTED)
            if (!GameFolder.resolve(dir, path).exists())
                absent.append(absent.length() > 0 ? ", " : "").append(path);
        if (absent.length() > 0)
            return new InstallationStatus(Kind.WARNING, "Mungkin bermasalah, tidak ada: " + absent);
        return new InstallationStatus(Kind.COMPATIBLE, "Siap dimainkan");
    }

    static String label(Kind kind) {
        switch (kind) {
            case COMPATIBLE: return "Compatible";
            case WARNING: return "Warning";
            case MISSING_REQUIRED_FILES: return "Missing Required Files";
            case UNSUPPORTED_DATA_LAYOUT: return "Unsupported Data Layout";
            case PERMISSION_REQUIRED: return "Permission Required";
            default: return "Folder Not Found";
        }
    }

    boolean playable() {
        return kind == Kind.COMPATIBLE || kind == Kind.WARNING;
    }
}
