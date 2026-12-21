package mu.alma.gtasa.port;

import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/**
 * v1.1.0 (55): a small JSON reader and the string quoting for the launcher's own files (installations.json,
 * launch.json, the .gtaind metadata). Objects are LinkedHashMap, arrays ArrayList, numbers Double (Long when they
 * have no fraction and fit), true/false Boolean, null null. Depth and size are bounded; anything malformed throws
 * IllegalArgumentException (the caller falls back to its .bak or a fresh state). Pure: host-tested.
 */
final class MiniJson {
    static final int MAX_DEPTH = 32;
    static final int MAX_CHARS = 4 << 20;

    private final String s;
    private int i;

    private MiniJson(String s) {
        this.s = s;
    }

    static Object parse(String text) {
        if (text == null || text.length() > MAX_CHARS)
            throw new IllegalArgumentException("no text or too long");
        MiniJson p = new MiniJson(text);
        p.space();
        Object v = p.value(0);
        p.space();
        if (p.i != text.length())
            throw new IllegalArgumentException("trailing text at " + p.i);
        return v;
    }

    @SuppressWarnings("unchecked")
    static Map<String, Object> object(String text) {
        Object v = parse(text);
        if (!(v instanceof Map))
            throw new IllegalArgumentException("not an object");
        return (Map<String, Object>) v;
    }

    private void space() {
        while (i < s.length() && (s.charAt(i) == ' ' || s.charAt(i) == '\n' || s.charAt(i) == '\r'
                || s.charAt(i) == '\t'))
            i++;
    }

    private Object value(int depth) {
        if (depth > MAX_DEPTH)
            throw new IllegalArgumentException("too deep");
        if (i >= s.length())
            throw new IllegalArgumentException("unexpected end");
        char c = s.charAt(i);
        if (c == '{')
            return obj(depth);
        if (c == '[')
            return arr(depth);
        if (c == '"')
            return str();
        if (s.startsWith("true", i)) {
            i += 4;
            return Boolean.TRUE;
        }
        if (s.startsWith("false", i)) {
            i += 5;
            return Boolean.FALSE;
        }
        if (s.startsWith("null", i)) {
            i += 4;
            return null;
        }
        return num();
    }

    private Map<String, Object> obj(int depth) {
        Map<String, Object> out = new LinkedHashMap<String, Object>();
        i++;
        space();
        if (i < s.length() && s.charAt(i) == '}') {
            i++;
            return out;
        }
        while (true) {
            space();
            if (i >= s.length() || s.charAt(i) != '"')
                throw new IllegalArgumentException("key expected at " + i);
            String key = str();
            space();
            expect(':');
            space();
            out.put(key, value(depth + 1));
            space();
            if (i < s.length() && s.charAt(i) == ',') {
                i++;
                continue;
            }
            expect('}');
            return out;
        }
    }

    private List<Object> arr(int depth) {
        List<Object> out = new ArrayList<Object>();
        i++;
        space();
        if (i < s.length() && s.charAt(i) == ']') {
            i++;
            return out;
        }
        while (true) {
            space();
            out.add(value(depth + 1));
            space();
            if (i < s.length() && s.charAt(i) == ',') {
                i++;
                continue;
            }
            expect(']');
            return out;
        }
    }

    private void expect(char c) {
        if (i >= s.length() || s.charAt(i) != c)
            throw new IllegalArgumentException("'" + c + "' expected at " + i);
        i++;
    }

    private String str() {
        expect('"');
        StringBuilder out = new StringBuilder();
        while (true) {
            if (i >= s.length())
                throw new IllegalArgumentException("unterminated string");
            char c = s.charAt(i++);
            if (c == '"')
                return out.toString();
            if (c < 0x20)
                throw new IllegalArgumentException("control character in a string");
            if (c != '\\') {
                out.append(c);
                continue;
            }
            if (i >= s.length())
                throw new IllegalArgumentException("unterminated escape");
            char e = s.charAt(i++);
            switch (e) {
                case '"': out.append('"'); break;
                case '\\': out.append('\\'); break;
                case '/': out.append('/'); break;
                case 'b': out.append('\b'); break;
                case 'f': out.append('\f'); break;
                case 'n': out.append('\n'); break;
                case 'r': out.append('\r'); break;
                case 't': out.append('\t'); break;
                case 'u':
                    if (i + 4 > s.length())
                        throw new IllegalArgumentException("short \\u escape");
                    try {
                        out.append((char) Integer.parseInt(s.substring(i, i + 4), 16));
                    } catch (NumberFormatException ex) {
                        throw new IllegalArgumentException("bad \\u escape");
                    }
                    i += 4;
                    break;
                default:
                    throw new IllegalArgumentException("bad escape \\" + e);
            }
        }
    }

    private Object num() {
        int start = i;
        if (i < s.length() && (s.charAt(i) == '-' || s.charAt(i) == '+'))
            i++;
        while (i < s.length() && "0123456789.eE+-".indexOf(s.charAt(i)) >= 0)
            i++;
        String n = s.substring(start, i);
        if (n.isEmpty())
            throw new IllegalArgumentException("value expected at " + start);
        try {
            double d = Double.parseDouble(n);
            if (Double.isNaN(d) || Double.isInfinite(d))
                throw new IllegalArgumentException("not a finite number");
            if (n.indexOf('.') < 0 && n.indexOf('e') < 0 && n.indexOf('E') < 0 && Math.abs(d) < 9.0e15)
                return Long.parseLong(n.startsWith("+") ? n.substring(1) : n);
            return d;
        } catch (NumberFormatException ex) {
            throw new IllegalArgumentException("bad number " + n);
        }
    }

    /** A JSON string literal for text (null: null). */
    static String quote(String text) {
        if (text == null)
            return "null";
        StringBuilder out = new StringBuilder(text.length() + 2).append('"');
        for (int k = 0; k < text.length(); k++) {
            char c = text.charAt(k);
            if (c == '"' || c == '\\')
                out.append('\\').append(c);
            else if (c == '\n')
                out.append("\\n");
            else if (c == '\r')
                out.append("\\r");
            else if (c == '\t')
                out.append("\\t");
            else if (c < 0x20 || c == 0x2028 || c == 0x2029)
                out.append(String.format("\\u%04x", (int) c));
            else
                out.append(c);
        }
        return out.append('"').toString();
    }

    // typed reads with a fallback (a missing or mistyped field is the fallback, never an exception)
    static String str(Map<String, Object> m, String key, String fallback) {
        Object v = m.get(key);
        return v instanceof String ? (String) v : fallback;
    }

    static long num(Map<String, Object> m, String key, long fallback) {
        Object v = m.get(key);
        return v instanceof Number ? ((Number) v).longValue() : fallback;
    }

    static boolean bool(Map<String, Object> m, String key, boolean fallback) {
        Object v = m.get(key);
        return v instanceof Boolean ? (Boolean) v : fallback;
    }
}
