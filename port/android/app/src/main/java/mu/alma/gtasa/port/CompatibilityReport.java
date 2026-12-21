package mu.alma.gtasa.port;

import java.io.File;
import java.util.ArrayList;
import java.util.List;

/**
 * v1.1.0 (55) P05: the Plugin Manager's rows and its "Salin Laporan Kompatibilitas" text: per file what the scanner
 * saw (static), what the launcher's policy decides, and what the game reported for the launcher's last session
 * (RuntimeStatus; another session's report is labelled as such). Static analysis is never shown as a runtime result.
 * Built off the UI thread (it hashes). Pure: host-tested.
 */
final class CompatibilityReport {
    static final class Row {
        final PluginScanner.Item item;
        final PluginPolicyFile.Decision decision;  // null: not something a loader runs
        final String runtime;
        /** v1.1.0 (55) P05b: a CLEO script's dependency analysis (static); null for anything else */
        final CleoDependencyScanner.Report cleo;

        Row(PluginScanner.Item item, PluginPolicyFile.Decision decision, String runtime,
                CleoDependencyScanner.Report cleo) {
            this.item = item;
            this.decision = decision;
            this.runtime = runtime;
            this.cleo = cleo;
        }

        /** the Plugin Manager's script status: DISABLED by the policy wins over the static verdict */
        String scriptStatus() {
            if (decision == PluginPolicyFile.Decision.DISABLED)
                return CleoDependencyScanner.Verdict.DISABLED.label;
            return cleo == null ? "" : cleo.verdict.label;
        }
    }

    final List<Row> rows = new ArrayList<Row>();
    final PluginPolicyFile policy;
    final RuntimeStatus status;
    final CleoDependencyScanner scanner;  // null: no dependency analysis (the registry asset was unreadable)

    private CompatibilityReport(PluginPolicyFile policy, RuntimeStatus status, CleoDependencyScanner scanner) {
        this.policy = policy;
        this.status = status;
        this.scanner = scanner;
    }

    static CompatibilityReport build(List<PluginScanner.Item> items, PluginPolicyFile policy, RuntimeStatus status) {
        return build(items, policy, status, null, "", "");
    }

    /** v1.1.0 (55) P05b: with every runnable CLEO script analysed (cached per installation, profile and file) */
    static CompatibilityReport build(List<PluginScanner.Item> items, PluginPolicyFile policy, RuntimeStatus status,
            CleoDependencyScanner scanner, String installationId, String profile) {
        CompatibilityReport r = new CompatibilityReport(policy, status, scanner);
        for (PluginScanner.Item it : items) {
            PluginPolicyFile.Decision d = it.runnable() ? policy.decide(it.rel, PluginScanner.sha256(it.file)) : null;
            String rt = it.wireKind().isEmpty() ? "" : status.stateOf(it.wireKind(), it.rel);
            CleoDependencyScanner.Report cleo = scanner != null && it.kind == PluginScanner.Kind.CLEO && it.runnable()
                    ? scanner.analyse(it.file, installationId, profile) : null;
            r.rows.add(new Row(it, d, rt, cleo));
        }
        return r;
    }

    int count(CleoDependencyScanner.Verdict verdict) {
        int n = 0;
        for (Row row : rows)
            if (row.cleo != null && row.scriptStatus().equals(verdict.label))
                n++;
        return n;
    }

    /** BUILT-IN SYSTEMS: what the registry says this build runs, and the Windows CLEO+/NewOpcodes files found */
    String extensionLines() {
        if (scanner == null)
            return "CLEO+ / NewOpcodes: registri tidak terbaca, status tidak diketahui";
        StringBuilder b = new StringBuilder();
        b.append(scanner.extensionLine("CLEO+", "CLEO+ (kompatibel, native)")).append('\n');
        b.append(scanner.extensionLine("NewOpcodes", "NewOpcodes (native)"));
        for (Row row : rows) {
            String name = row.item.file.getName().toLowerCase(java.util.Locale.ROOT);
            if (row.item.kind == PluginScanner.Kind.WINDOWS
                    && (name.startsWith("cleo+") || name.startsWith("newopcodes")))
                b.append('\n').append(row.item.shown).append(": plugin Windows, tidak dijalankan; perintah di atas "
                        + "tersedia native tanpa file ini");
        }
        return b.toString();
    }

    int count(PluginScanner.Kind kind) {
        int n = 0;
        for (Row row : rows)
            if (row.item.kind == kind)
                n++;
        return n;
    }

    int count(PluginPolicyFile.Decision d) {
        int n = 0;
        for (Row row : rows)
            if (row.decision == d)
                n++;
        return n;
    }

    int count(PluginScanner.Compat c) {
        int n = 0;
        for (Row row : rows)
            if (row.item.compat == c)
                n++;
        return n;
    }

    int duplicates() {
        int n = 0;
        for (Row row : rows)
            if (!row.item.duplicateOf.isEmpty())
                n++;
        return n;
    }

    String policyLine() {
        if (policy.safeMode)
            return "Safe Mode: tidak ada plugin/skrip yang dijalankan";
        if (!policy.present)
            return "Belum ada .gtaind/plugins.conf: semua yang ditemukan dijalankan (seperti v1.0.4); dibuat saat PLAY";
        if (!policy.valid)
            return ".gtaind/plugins.conf rusak: tidak ada plugin/skrip yang dijalankan sampai ditulis ulang";
        return "Izin: " + policy.approved.size() + " file diizinkan, " + policy.disabled.size() + " dinonaktifkan";
    }

    String statusLine() {
        switch (status.freshness) {
            case CURRENT:
                return "Status runtime: sesi terakhir (" + status.sessionId + ", tahap " + status.stage + ")";
            case PREVIOUS_SESSION:
                return "Status runtime: dari sesi sebelumnya (" + status.sessionId + "), bukan PLAY terakhir";
            default:
                return "Status runtime: belum ada (main sekali dulu)";
        }
    }

    static String rowLine(Row row) {
        PluginScanner.Item it = row.item;
        StringBuilder b = new StringBuilder();
        b.append(it.kind.name().toLowerCase(java.util.Locale.ROOT)).append("  ").append(it.shown).append("  [")
                .append(it.compat.label);
        if (!it.detail.isEmpty() && !it.detail.equals(it.compat.label) && !it.detail.equals("CLEO"))
            b.append(": ").append(it.detail);
        b.append(']');
        if (row.decision != null)
            b.append("  izin: ").append(PluginPolicyFile.describe(row.decision));
        if (!row.runtime.isEmpty())
            b.append("  runtime: ").append(row.runtime);
        if (!it.duplicateOf.isEmpty())
            b.append("  (nama sama dengan ").append(it.duplicateOf).append(": keduanya jalan)");
        if (row.cleo != null)
            b.append("  pindai: ").append(row.decision == PluginPolicyFile.Decision.DISABLED
                    ? row.scriptStatus() : row.cleo.line());
        return b.toString();
    }

    /** the text "Salin Laporan Kompatibilitas" copies */
    String text(String installation, File gameDir, String appVersion) {
        StringBuilder b = new StringBuilder();
        b.append("GTA IND - Laporan Kompatibilitas Plugin\n");
        b.append("Aplikasi: ").append(appVersion).append('\n');
        b.append("Game: ").append(installation).append(" (").append(gameDir.getAbsolutePath()).append(")\n");
        b.append(policyLine()).append('\n').append(statusLine()).append('\n');
        b.append("Ringkasan: ASI ").append(count(PluginScanner.Kind.ASI)).append(", CLEO ")
                .append(count(PluginScanner.Kind.CLEO)).append(", Lua ").append(count(PluginScanner.Kind.LUA))
                .append(", Windows PE ").append(count(PluginScanner.Compat.WINDOWS_PE)).append(", teks tanpa skrip ")
                .append(count(PluginScanner.Kind.TEXT_ORPHAN)).append(", nama ganda ").append(duplicates())
                .append(", menunggu izin ").append(count(PluginPolicyFile.Decision.PENDING)
                        + count(PluginPolicyFile.Decision.CHANGED)).append('\n');
        b.append("Catatan: hasil pindai statis bukan bukti berjalan; status runtime hanya dari sesi yang sama.\n\n");
        for (Row row : rows)
            b.append(rowLine(row)).append('\n');
        if (scanner != null) {
            b.append("\nDependensi CLEO (analisis statis, bukan bukti berjalan; registri ").append(
                    scanner.version.substring(0, 12)).append(")\n");
            b.append(extensionLines()).append('\n');
            for (CleoDependencyScanner.Verdict v : CleoDependencyScanner.Verdict.values())
                b.append(v.label).append(": ").append(count(v)).append('\n');
            for (Row row : rows)
                if (row.cleo != null && !row.cleo.missing.isEmpty())
                    b.append(row.item.shown).append(" butuh: ").append(CleoDependencyScanner.join(row.cleo.missing,
                            20)).append('\n');
        }
        return b.toString();
    }

}
