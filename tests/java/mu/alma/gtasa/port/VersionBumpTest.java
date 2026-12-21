package mu.alma.gtasa.port;

import java.io.File;
import java.lang.reflect.Method;
import java.net.URL;
import java.net.URLClassLoader;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.nio.file.Paths;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

import javax.tools.JavaCompiler;
import javax.tools.ToolProvider;

/**
 * v1.1.0 (61) (REG-198, REG-199): the one version bump of the release. build.gradle says versionCode 61 /
 * versionName '1.1.0' and hands both to CMake (the session fingerprint); UpdateChecker's own Version class (compiled
 * here from its source text: the rest of the file needs Android) orders 1.0.4 < 1.1.0, so a 1.0.4 install offers the
 * update and 1.1.0 does not offer itself.
 */
public class VersionBumpTest {
    static final String SRC = System.getProperty("gtaind.javasrc", "port/android/app/src/main/java");

    static String read(String path) throws Exception {
        return new String(Files.readAllBytes(Paths.get(path)), StandardCharsets.UTF_8).replace("\r\n", "\n");
    }

    /** the text of `static final class Version {` through its closing brace (braces counted) */
    static String versionClass(String source) {
        int at = source.indexOf("    static final class Version {");
        if (at < 0)
            return null;
        int depth = 0;
        for (int i = source.indexOf('{', at); i < source.length(); i++) {
            char c = source.charAt(i);
            if (c == '{')
                depth++;
            else if (c == '}' && --depth == 0)
                return source.substring(at, i + 1);
        }
        return null;
    }

    public static void main(String[] args) throws Exception {
        Check.begin("build.gradle: versionCode 77, versionName EOL, both handed to the native build", "REG-198");
        String gradle = read("port/android/app/build.gradle");
        Matcher code = Pattern.compile("(?m)^\\s*versionCode\\s+(\\d+)\\s*$").matcher(gradle);
        Matcher name = Pattern.compile("(?m)^\\s*versionName\\s+'([^']*)'\\s*$").matcher(gradle);
        Check.that(code.find(), "a versionCode line");
        Check.eq(code.group(1), "77", "versionCode");
        Check.that(!code.find(), "one versionCode line");
        Check.that(name.find(), "a versionName line");
        Check.eq(name.group(1), "EOL", "versionName");
        Check.that(!name.find(), "one versionName line");
        Check.that(gradle.contains("\"-DGTAIND_VERSION_NAME=${versionName}\"")
                && gradle.contains("\"-DGTAIND_VERSION_CODE=${versionCode}\""), "CMake gets both (session fingerprint)");

        Check.begin("UpdateChecker.Version: 1.0.4 < 1.1.0, the formats the release tags use", "REG-199");
        String checker = read(SRC + "/mu/alma/gtasa/port/UpdateChecker.java");
        String version = versionClass(checker);
        Check.that(version != null, "UpdateChecker has its Version class");
        JavaCompiler javac = ToolProvider.getSystemJavaCompiler();
        Check.that(javac != null, "a JDK (javax.tools) runs this suite");
        if (version != null && javac != null) {
            Path dir = Files.createTempDirectory("gtaind-version");
            File src = dir.resolve("V.java").toFile();
            String unit = "public class V {\n" + version.replace("    static final class Version {",
                    "    public static final class Version {") + "\n}\n";
            Files.write(src.toPath(), unit.getBytes(StandardCharsets.UTF_8));
            int built = javac.run(null, null, null, "-d", dir.toString(), src.getPath());
            Check.eq(built, 0, "the production Version class compiles on its own");
            if (built == 0) {
                try (URLClassLoader loader = new URLClassLoader(new URL[]{dir.toUri().toURL()})) {
                    Class<?> v = loader.loadClass("V$Version");
                    Method parse = v.getDeclaredMethod("parse", String.class);
                    parse.setAccessible(true);
                    Method compare = null;
                    for (Method m : v.getDeclaredMethods())
                        if (m.getName().equals("compareTo") && m.getParameterTypes().length == 1
                                && m.getParameterTypes()[0] == v)
                            compare = m;
                    Check.that(compare != null, "Version.compareTo(Version)");
                    if (compare != null) {
                        compare.setAccessible(true);
                        Object old = parse.invoke(null, "1.0.4"), now = parse.invoke(null, "1.1.0");
                        Object tag = parse.invoke(null, "v1.1.0"), build = parse.invoke(null, "1.1.0+55");
                        Object beta = parse.invoke(null, "1.1.0-beta");
                        Check.that(old != null && now != null && tag != null && build != null && beta != null,
                                "1.0.4, 1.1.0, v1.1.0, 1.1.0+55, 1.1.0-beta parse");
                        if (old != null && now != null && tag != null && build != null) {
                            Check.that((Integer) compare.invoke(old, now) < 0, "1.0.4 < 1.1.0: the update is offered");
                            Check.that((Integer) compare.invoke(now, old) > 0, "1.1.0 > 1.0.4");
                            Check.eq(compare.invoke(now, tag), 0, "v1.1.0 = 1.1.0: no update offered to itself");
                            Check.eq(compare.invoke(now, build), 0, "1.1.0+55 = 1.1.0");
                            Object v56 = parse.invoke(null, "v1.1.0+56");
                            Object eol = parse.invoke(null, "EOL+77");
                            Check.eq(eol.toString(), "EOL+77", "EOL build");
                            Check.that((Integer)compare.invoke(eol,parse.invoke(null,"EOL+76")) > 0, "EOL 77 follows 76");
                            Check.that((Integer)compare.invoke(parse.invoke(null,"EOL+64"),parse.invoke(null,"EOL+63")) > 0, "EOL 64 follows 63");
                            Check.that((Integer)compare.invoke(eol,parse.invoke(null,"v1.1.0+61")) > 0, "EOL follows 61");
                            Check.eq(compare.invoke(eol,parse.invoke(null,"vEOL")), 0, "EOL does not update to itself");
                            Check.that(parse.invoke(null,"EOL+oops")==null, "invalid EOL tag");
                            Object v57 = parse.invoke(null, "v1.1.0+57");
                            Check.that((Integer)compare.invoke(v57, v56) > 0, "57 newer than 56");
                            Object v58 = parse.invoke(null, "v1.1.0+58");
                            Check.that((Integer)compare.invoke(v58, v57) > 0, "58 newer than 57");
                            Check.that((Integer)compare.invoke(parse.invoke(null, "v1.1.0+61"), parse.invoke(null, "v1.1.0+60")) > 0, "61 newer than 60");
                            Object v59 = parse.invoke(null, "v1.1.0+59");
                            Check.that((Integer)compare.invoke(parse.invoke(null, "v1.1.0+60"), v59) > 0, "60 newer than 59");
                            Check.that((Integer)compare.invoke(v59, v58) > 0, "59 newer than 58");
                            Check.that((Integer)compare.invoke(v56, build) > 0, "56 newer than 55");
                            Check.that((Integer)compare.invoke(build, v56) < 0, "no downgrade");
                            Check.eq(compare.invoke(v56, v56), 0, "no self update");
                            Check.eq(v56.toString(), "1.1.0+56", "distinct dismissal key");
                            Object nine = parse.invoke(null, "1.0.10");
                            Check.that((Integer) compare.invoke(nine, now) < 0, "1.0.10 < 1.1.0 (numbers, not text)");
                            Check.that((Integer) compare.invoke(nine, parse.invoke(null, "1.0.9")) > 0,
                                    "1.0.10 > 1.0.9 (numbers, not text)");
                        }
                        Check.that(parse.invoke(null, "1.1.0.55") == null && parse.invoke(null, "") == null,
                                "four parts or nothing: not a version");
                    }
                }
            }
            for (File f : dir.toFile().listFiles())
                f.delete();
            dir.toFile().delete();
        }
        Check.finish("VersionBumpTest");
    }
}
