package mu.alma.gtasa.port;

/**
 * v1.1.0 (55): the Java host suite's assertions (no JUnit: tests/tools/run_all.py runs each *Test's main with the
 * JDK alone). A case names the REG-/XF- ids it covers.
 */
final class Check {
    private static int checks, failures;
    private static String currentCase = "", currentIds = "";

    private Check() {
    }

    static void begin(String name, String ids) {
        currentCase = name;
        currentIds = ids;
    }

    static void that(boolean ok, String what) {
        checks++;
        if (!ok) {
            failures++;
            System.out.println("FAIL [" + currentIds + "] " + currentCase + ": " + what);
        }
    }

    static void eq(Object a, Object b, String what) {
        boolean ok = a == null ? b == null : a.equals(b);
        that(ok, what + " (got " + a + ", want " + b + ")");
    }

    static void finish(String suite) {
        System.out.println("SUITE " + suite + ": " + checks + " checks, " + failures + " failures");
        System.exit(failures == 0 && checks > 0 ? 0 : 1);
    }
}
