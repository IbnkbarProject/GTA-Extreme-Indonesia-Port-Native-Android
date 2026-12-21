package mu.alma.gtasa.port;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.Set;

/**
 * EOL (65) P07: Deterministic validator for structured AI JSON suggestions.
 * Rejects malformed JSON, duplicate keys, unknown fields, unknown/unimplemented capabilities, fake evidence IDs,
 * unsupported conversions, conflicts, and out-of-range values.
 * ALWAYS recomputes actual numeric/text parameter values deterministically from the real companion config files.
 * Pure Java for host unit tests.
 */
final class AsiProfileValidator {
    static final Set<String> TOP_KEYS = new HashSet<String>(Arrays.asList(
            "schema", "category", "suggestions", "unresolved"));
    static final Set<String> SUGGESTION_KEYS = new HashSet<String>(Arrays.asList(
            "capability", "evidence", "mapping"));
    static final Set<String> ALLOWED_MAPPINGS = new HashSet<String>(Arrays.asList(
            "rgb_8bit", "rgb_pack_24bit", "clamp_int", "bool_0_1", "sanitize_hud_text",
            "aiming_sets_to_mm", "vk_code", "percent_to_timescale", "identity"));

    static final class ValidationResult {
        final boolean valid;
        final String category;
        final List<AsiProfileSpec.FeatureBinding> accepted = new ArrayList<AsiProfileSpec.FeatureBinding>();
        final List<String> unresolved = new ArrayList<String>();
        final List<String> rejectedReasons = new ArrayList<String>();

        ValidationResult(boolean valid, String category) {
            this.valid = valid;
            this.category = category == null ? "UNKNOWN" : category;
        }
    }

    private AsiProfileValidator() {
    }

    static ValidationResult validateAiJson(String rawJson, AsiStaticAnalyzer.AnalysisResult analysis) {
        if (rawJson == null || rawJson.trim().isEmpty()) {
            ValidationResult r = new ValidationResult(false, "UNKNOWN");
            r.rejectedReasons.add("Keluaran AI kosong.");
            return r;
        }
        String trimmed = rawJson.trim();
        if (trimmed.length() > 16384) {
            ValidationResult r = new ValidationResult(false, "UNKNOWN");
            r.rejectedReasons.add("Keluaran AI melebihi batas ukuran 16 KiB.");
            return r;
        }

        StrictParser parser = new StrictParser(trimmed);
        Object rootObj;
        try {
            rootObj = parser.parseValue(0);
            parser.skipWs();
            if (parser.pos != parser.len) {
                throw new IllegalArgumentException("Karakter tambahan setelah JSON");
            }
        } catch (IllegalArgumentException e) {
            ValidationResult r = new ValidationResult(false, "UNKNOWN");
            r.rejectedReasons.add("JSON AI tidak valid: " + e.getMessage());
            return r;
        }

        if (!(rootObj instanceof StrictObject)) {
            ValidationResult r = new ValidationResult(false, "UNKNOWN");
            r.rejectedReasons.add("Akar keluaran AI bukan objek JSON.");
            return r;
        }
        StrictObject root = (StrictObject) rootObj;
        for (String key : root.keys) {
            if (!TOP_KEYS.contains(key)) {
                ValidationResult r = new ValidationResult(false, "UNKNOWN");
                r.rejectedReasons.add("Field tak dikenal pada JSON AI: " + key);
                return r;
            }
        }
        Object schemaVal = root.map.get("schema");
        if (!(schemaVal instanceof Number) || ((Number) schemaVal).longValue() != 1L) {
            ValidationResult r = new ValidationResult(false, "UNKNOWN");
            r.rejectedReasons.add("Schema JSON AI tidak cocok (wajib 1).");
            return r;
        }
        Object catVal = root.map.get("category");
        String category = catVal instanceof String ? AsiStaticAnalyzer.sanitizeToken((String) catVal, 24) : "UNKNOWN";
        Object suggObj = root.map.get("suggestions");
        Object unresObj = root.map.get("unresolved");
        if (!(suggObj instanceof List) || !(unresObj instanceof List)) {
            ValidationResult r = new ValidationResult(false, category);
            r.rejectedReasons.add("Field suggestions/unresolved wajib berupa array.");
            return r;
        }

        ValidationResult result = new ValidationResult(true, category);
        Set<String> seenCapabilities = new HashSet<String>();
        for (Object item : (List<?>) unresObj) {
            if (item instanceof String) {
                String clean = AsiStaticAnalyzer.sanitizeToken((String) item, 64);
                if (!clean.isEmpty()) {
                    result.unresolved.add(clean);
                }
            }
        }

        for (Object item : (List<?>) suggObj) {
            if (!(item instanceof StrictObject)) {
                result.rejectedReasons.add("Entri saran bukan objek JSON.");
                continue;
            }
            StrictObject s = (StrictObject) item;
            boolean badKey = false;
            for (String k : s.keys) {
                if (!SUGGESTION_KEYS.contains(k)) {
                    result.rejectedReasons.add("Field saran tidak diizinkan: " + k);
                    badKey = true;
                }
            }
            if (badKey) continue;

            Object capObj = s.map.get("capability");
            Object evObj = s.map.get("evidence");
            Object mapObj = s.map.get("mapping");
            if (!(capObj instanceof String) || !(evObj instanceof List) || !(mapObj instanceof String)) {
                result.rejectedReasons.add("Tipe field capability/evidence/mapping tidak valid.");
                continue;
            }
            String capId = ((String) capObj).trim();
            String mapping = ((String) mapObj).trim();

            AsiCapabilitiesGen.Entry entry = AsiCapabilitiesGen.find(capId);
            if (entry == null) {
                result.rejectedReasons.add("Capability tidak dikenal: " + capId);
                continue;
            }
            if (!entry.implStatus.isImplemented() || "NONE".equals(entry.handlerId)) {
                result.rejectedReasons.add("Capability belum diimplementasikan: " + capId);
                result.unresolved.add(capId);
                continue;
            }
            if (!ALLOWED_MAPPINGS.contains(mapping)) {
                result.rejectedReasons.add("Konversi mapping tidak didukung: " + mapping);
                continue;
            }
            if (!seenCapabilities.add(capId)) {
                result.rejectedReasons.add("Duplikasi capability: " + capId);
                continue;
            }
            boolean conflictFound = false;
            for (String conflict : entry.conflicts) {
                if (seenCapabilities.contains(conflict)) {
                    result.rejectedReasons.add("Konflik capability: " + capId + " vs " + conflict);
                    conflictFound = true;
                }
            }
            if (conflictFound) continue;

            // Validate every evidence ID actually exists in the real static analysis bundle
            List<?> evList = (List<?>) evObj;
            if (evList.isEmpty()) {
                result.rejectedReasons.add("Saran tanpa bukti (evidence kosong): " + capId);
                continue;
            }
            AsiStaticAnalyzer.EvidenceItem primaryEvidence = null;
            boolean allEvidenceReal = true;
            for (Object e : evList) {
                if (!(e instanceof String)) {
                    allEvidenceReal = false;
                    break;
                }
                AsiStaticAnalyzer.EvidenceItem real = analysis.findEvidence((String) e);
                if (real == null) {
                    allEvidenceReal = false;
                    result.rejectedReasons.add("Evidence fiktif ditolak: " + e + " (" + capId + ")");
                    break;
                }
                if (primaryEvidence == null) {
                    primaryEvidence = real;
                }
            }
            if (!allEvidenceReal || primaryEvidence == null) {
                continue;
            }

            // Recompute actual value deterministically from the REAL evidence item — never trust AI values!
            String resolved = recomputeFromEvidence(entry, primaryEvidence, mapping);
            if (resolved == null) {
                result.rejectedReasons.add("Nilai bukti tidak memenuhi batas " + capId + ": " + primaryEvidence.value);
                continue;
            }
            result.accepted.add(new AsiProfileSpec.FeatureBinding(
                    entry.id, entry.handlerId, primaryEvidence.id, primaryEvidence.source, mapping, resolved));
        }

        // Strict rule: if AI produced suggestions that were ALL rejected, mark invalid
        if (!((List<?>) suggObj).isEmpty() && result.accepted.isEmpty()) {
            return invalidCopy(result);
        }
        return result;
    }

    private static ValidationResult invalidCopy(ValidationResult src) {
        ValidationResult r = new ValidationResult(false, src.category);
        r.unresolved.addAll(src.unresolved);
        r.rejectedReasons.addAll(src.rejectedReasons);
        return r;
    }

    /** Deterministically extracts & validates the real runtime value from a real EvidenceItem. */
    static String recomputeFromEvidence(AsiCapabilitiesGen.Entry entry,
                                        AsiStaticAnalyzer.EvidenceItem ev,
                                        String mapping) {
        if (ev == null || ev.value == null || "binary".equals(ev.source)) {
            return null;
        }
        String val = ev.value.trim();
        switch (entry.id) {
            case "hud.radar.health_color":
            case "hud.radar.armour_color":
            case "hud.radar.breath_color": {
                int packed = parseRgb24(val);
                if (packed < 0) return null;
                int slot = entry.id.contains("health") ? 0 : entry.id.contains("armour") ? 1 : 2;
                return slot + ":" + packed;
            }
            case "hud.radar.bg_alpha": {
                Integer a = parseIntInRange(val, 0, 255);
                return a == null ? null : String.valueOf(a);
            }
            case "hud.text.overlay": {
                String clean = sanitizeHudText(val);
                return clean.isEmpty() ? null : clean;
            }
            case "hud.fps.display": {
                Boolean b = parseBool(val);
                return b == null ? null : (b ? "1" : "0");
            }
            case "env.weather.force": {
                Integer w = parseIntInRange(val, 0, 22);
                return w == null ? null : String.valueOf(w);
            }
            case "env.clock.set": {
                Integer h = parseIntInRange(val, 0, 23);
                return h == null ? null : String.valueOf(h);
            }
            case "gfx.infrared.vision": {
                Boolean b = parseBool(val);
                return b == null ? null : (b ? "1" : "0");
            }
            case "input.key_trigger.slow_motion": {
                Integer vk = parseIntInRange(val, 1, 255);
                return vk == null ? null : (vk + ":35");
            }
            case "input.key_trigger.weather_cycle": {
                Integer vk = parseIntInRange(val, 1, 255);
                return vk == null ? null : (vk + ":1");
            }
            case "input.key_trigger.hud_toggle": {
                Integer vk = parseIntInRange(val, 1, 255);
                return vk == null ? null : String.valueOf(vk);
            }
            case "camera.shoulder.weapon_offset": {
                return parseAimOffsetMm(ev.key, val);
            }
            default:
                return null;
        }
    }

    static int parseRgb24(String val) {
        String[] parts = val.split("[\\s,;]+");
        if (parts.length >= 3) {
            Integer r = parseIntInRange(parts[0], 0, 255);
            Integer g = parseIntInRange(parts[1], 0, 255);
            Integer b = parseIntInRange(parts[2], 0, 255);
            if (r == null || g == null || b == null) return -1;
            return (r << 16) | (g << 8) | b;
        }
        String hex = val.startsWith("#") ? val.substring(1) : val.startsWith("0x") || val.startsWith("0X") ? val.substring(2) : "";
        if (hex.length() == 6) {
            try {
                int parsed = Integer.parseInt(hex, 16);
                return (parsed >= 0 && parsed <= 0xFFFFFF) ? parsed : -1;
            } catch (NumberFormatException e) {
                return -1;
            }
        }
        return -1;
    }

    static String parseAimOffsetMm(String key, String val) {
        String[] WEAPONS = {"COLT45", "SILENCED", "DESERTEAGLE", "CHROMEGUN", "SAWNOFF", "SHOTGSPA",
                "MICROUZI", "MP5", "AK47", "M4", "TEC9", "CUNTGUN", "SNIPER", "ROCKETLA", "HEATSEEK", "FLAME", "MINIGUN"};
        int idx = -1;
        String k = key.toUpperCase(Locale.ROOT);
        for (int i = 0; i < WEAPONS.length; i++) {
            if (k.equals(WEAPONS[i]) || k.equals(String.valueOf(i + 22))) {
                idx = i;
                break;
            }
        }
        if (idx < 0) return null;
        String[] parts = val.split("[\\s,;]+");
        if (parts.length != 3) return null;
        try {
            float x = Math.abs(Float.parseFloat(parts[0]));
            float y = Float.parseFloat(parts[1]);
            float z = Float.parseFloat(parts[2]);
            if (!Float.isFinite(x) || !Float.isFinite(y) || !Float.isFinite(z)) return null;
            if (x > 0.8f || y < -1.5f || y > 0.8f || z < -0.35f || z > 0.5f) return null;
            int dist = Math.round(1470f - y * 1000f);
            int side = Math.round(x * 1000f);
            int lift = Math.round(z * 1000f);
            if (dist < 650 || dist > 4000 || side < 0 || side > 800 || lift < -350 || lift > 500) return null;
            return idx + ":" + dist + ":" + side + ":" + lift;
        } catch (NumberFormatException e) {
            return null;
        }
    }

    static Integer parseIntInRange(String s, int lo, int hi) {
        if (s == null) return null;
        try {
            int v = Integer.parseInt(s.trim());
            return v >= lo && v <= hi ? v : null;
        } catch (NumberFormatException e) {
            return null;
        }
    }

    static Boolean parseBool(String s) {
        if (s == null) return null;
        String l = s.trim().toLowerCase(Locale.ROOT);
        if (l.equals("1") || l.equals("true") || l.equals("yes") || l.equals("on")) return Boolean.TRUE;
        if (l.equals("0") || l.equals("false") || l.equals("no") || l.equals("off")) return Boolean.FALSE;
        return null;
    }

    static String sanitizeHudText(String s) {
        if (s == null) return "";
        StringBuilder b = new StringBuilder(63);
        for (int i = 0; i < s.length() && b.length() < 63; i++) {
            char c = s.charAt(i);
            b.append(c >= 0x20 && c <= 0x7E ? c : ' ');
        }
        return b.toString().trim();
    }

    // ---- Strict JSON parser that rejects duplicate keys and trailing junk ----

    private static final class StrictObject {
        final List<String> keys = new ArrayList<String>();
        final java.util.Map<String, Object> map = new java.util.LinkedHashMap<String, Object>();
    }

    private static final class StrictParser {
        private final String s;
        final int len;
        int pos;

        StrictParser(String s) {
            this.s = s;
            this.len = s.length();
        }

        void skipWs() {
            while (pos < len) {
                char c = s.charAt(pos);
                if (c == ' ' || c == '\t' || c == '\n' || c == '\r') pos++;
                else break;
            }
        }

        Object parseValue(int depth) {
            if (depth > 8) throw new IllegalArgumentException("JSON terlalu dalam");
            skipWs();
            if (pos >= len) throw new IllegalArgumentException("EOF tak terduga");
            char c = s.charAt(pos);
            if (c == '{') return parseObject(depth + 1);
            if (c == '[') return parseArray(depth + 1);
            if (c == '"') return parseString();
            if (c == 't' && s.startsWith("true", pos)) { pos += 4; return Boolean.TRUE; }
            if (c == 'f' && s.startsWith("false", pos)) { pos += 5; return Boolean.FALSE; }
            if (c == 'n' && s.startsWith("null", pos)) { pos += 4; return null; }
            if (c == '-' || (c >= '0' && c <= '9')) return parseNumber();
            throw new IllegalArgumentException("Token tidak valid di posisi " + pos);
        }

        StrictObject parseObject(int depth) {
            pos++; // '{'
            StrictObject obj = new StrictObject();
            skipWs();
            if (pos < len && s.charAt(pos) == '}') {
                pos++;
                return obj;
            }
            while (true) {
                skipWs();
                if (pos >= len || s.charAt(pos) != '"') {
                    throw new IllegalArgumentException("Kunci objek harus berupa string");
                }
                String key = parseString();
                if (obj.map.containsKey(key)) {
                    throw new IllegalArgumentException("Duplikasi kunci JSON: " + key);
                }
                skipWs();
                if (pos >= len || s.charAt(pos) != ':') {
                    throw new IllegalArgumentException("Diharapkan ':' setelah kunci");
                }
                pos++;
                Object val = parseValue(depth);
                obj.keys.add(key);
                obj.map.put(key, val);
                skipWs();
                if (pos >= len) throw new IllegalArgumentException("Objek JSON tidak tertutup");
                char next = s.charAt(pos++);
                if (next == '}') return obj;
                if (next != ',') throw new IllegalArgumentException("Diharapkan ',' atau '}'");
            }
        }

        List<Object> parseArray(int depth) {
            pos++; // '['
            List<Object> list = new ArrayList<Object>();
            skipWs();
            if (pos < len && s.charAt(pos) == ']') {
                pos++;
                return list;
            }
            while (true) {
                list.add(parseValue(depth));
                if (list.size() > 64) throw new IllegalArgumentException("Array JSON terlalu panjang");
                skipWs();
                if (pos >= len) throw new IllegalArgumentException("Array JSON tidak tertutup");
                char next = s.charAt(pos++);
                if (next == ']') return list;
                if (next != ',') throw new IllegalArgumentException("Diharapkan ',' atau ']'");
            }
        }

        String parseString() {
            pos++; // '"'
            StringBuilder b = new StringBuilder();
            while (pos < len) {
                char c = s.charAt(pos++);
                if (c == '"') return b.toString();
                if (c == '\\') {
                    if (pos >= len) throw new IllegalArgumentException("Escape terpotong");
                    char e = s.charAt(pos++);
                    switch (e) {
                        case '"': b.append('"'); break;
                        case '\\': b.append('\\'); break;
                        case '/': b.append('/'); break;
                        case 'b': b.append('\b'); break;
                        case 'f': b.append('\f'); break;
                        case 'n': b.append('\n'); break;
                        case 'r': b.append('\r'); break;
                        case 't': b.append('\t'); break;
                        case 'u':
                            if (pos + 4 > len) throw new IllegalArgumentException("Unicode escape terpotong");
                            try {
                                b.append((char) Integer.parseInt(s.substring(pos, pos + 4), 16));
                            } catch (NumberFormatException ex) {
                                throw new IllegalArgumentException("Unicode escape tidak valid");
                            }
                            pos += 4;
                            break;
                        default:
                            throw new IllegalArgumentException("Escape tidak dikenal");
                    }
                } else if (c < 0x20) {
                    throw new IllegalArgumentException("Karakter kontrol di dalam string JSON");
                } else {
                    b.append(c);
                }
                if (b.length() > 1024) throw new IllegalArgumentException("String JSON terlalu panjang");
            }
            throw new IllegalArgumentException("String JSON tidak tertutup");
        }

        Number parseNumber() {
            int start = pos;
            if (s.charAt(pos) == '-') pos++;
            while (pos < len && Character.isDigit(s.charAt(pos))) pos++;
            if (pos < len && s.charAt(pos) == '.') {
                throw new IllegalArgumentException("Bilangan desimal tidak diizinkan pada skema");
            }
            try {
                return Long.parseLong(s.substring(start, pos));
            } catch (NumberFormatException e) {
                throw new IllegalArgumentException("Angka JSON tidak valid");
            }
        }
    }
}
