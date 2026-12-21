// REG-043 Low-memory handling, REG-044 Android Go performance tier. Production header: mem_policy.h.
#include "harness.h"
#include "mem_policy.h"

int main()
{
    CASE("thresholds: 7 % / 4 % of RAM with Go floors (TECNO KL4 3794 MB)", "REG-043,REG-044");
    {
        CHECK_EQ(PortMemLowMb(3794, true), 320u);
        CHECK_EQ(PortMemCriticalMb(3794, true), 200u);
        CHECK_EQ(PortMemLowMb(3794, false), 259u);  // 3794 / 100 * 7 = 259, over the 256 floor
        CHECK_EQ(PortMemCriticalMb(12000, false), 480u);
    }

    CASE("pressure levels from MemAvailable, unknown memory is no pressure", "REG-043");
    {
        CHECK_EQ(PortMemPressureFor(-1, 3794, true), PORT_MEM_NONE);
        CHECK_EQ(PortMemPressureFor(100, 0, true), PORT_MEM_NONE);
        CHECK_EQ(PortMemPressureFor(150, 3794, true), PORT_MEM_CRITICAL);
        CHECK_EQ(PortMemPressureFor(250, 3794, true), PORT_MEM_LOW);
        CHECK_EQ(PortMemPressureFor(900, 3794, true), PORT_MEM_NONE);
    }

    CASE("trim targets follow what is in use, capped and floored (v48: 240 of 320 cap freed nothing)", "REG-043");
    {
        const unsigned MB = PORT_MEM_MB;
        CHECK_EQ(PortMemTrimTarget(PORT_MEM_LOW, 180 * MB, 320 * MB), 135 * MB);
        CHECK_EQ(PortMemTrimTarget(PORT_MEM_CRITICAL, 180 * MB, 320 * MB), 90 * MB);
        CHECK_EQ(PortMemTrimTarget(PORT_MEM_CRITICAL, 60 * MB, 320 * MB), PORT_MEM_TRIM_FLOOR);
        CHECK_EQ(PortMemTrimTarget(PORT_MEM_CRITICAL, 400 * MB, 320 * MB), 160 * MB);
        CHECK_EQ(PortMemTrimTarget(20, 180 * MB, 320 * MB), 0u);
    }

    CASE("cap lowering only on critical, never under the floor, never raised (V2507: 256 -> 224)", "REG-043");
    {
        const unsigned MB = PORT_MEM_MB;
        CHECK_EQ(PortMemCapAfter(PORT_MEM_CRITICAL, 256 * MB), 224 * MB);
        CHECK_EQ(PortMemCapAfter(PORT_MEM_LOW, 256 * MB), 256 * MB);
        CHECK_EQ(PortMemCapAfter(PORT_MEM_CRITICAL, 130 * MB), PORT_MEM_CAP_FLOOR);
        CHECK_EQ(PortMemCapAfter(PORT_MEM_CRITICAL, 100 * MB), 100 * MB);
    }

    CASE("watch acts on a rising level at once, repeats only after its time, survives the clock wrap", "REG-043");
    {
        PortMemWatch w;
        PortMemWatchInit(w);
        CHECK_EQ(PortMemWatchStep(w, PORT_MEM_LOW, 1000), PORT_MEM_LOW);
        CHECK_EQ(PortMemWatchStep(w, PORT_MEM_LOW, 2000), PORT_MEM_NONE);
        CHECK_EQ(PortMemWatchStep(w, PORT_MEM_CRITICAL, 2100), PORT_MEM_CRITICAL);
        CHECK_EQ(PortMemWatchStep(w, PORT_MEM_CRITICAL, 2100 + PORT_MEM_CRITICAL_REPEAT_MS - 1), PORT_MEM_NONE);
        CHECK_EQ(PortMemWatchStep(w, PORT_MEM_CRITICAL, 2100 + PORT_MEM_CRITICAL_REPEAT_MS), PORT_MEM_CRITICAL);
        PortMemWatchInit(w);
        CHECK_EQ(PortMemWatchStep(w, PORT_MEM_LOW, 0xFFFFFF00u), PORT_MEM_LOW);
        CHECK_EQ(PortMemWatchStep(w, PORT_MEM_LOW, 0xFFFFFF00u + PORT_MEM_LOW_REPEAT_MS), PORT_MEM_LOW);
    }

    CASE("/proc/meminfo parsing", "REG-043");
    {
        const char *text = "MemTotal:        3885056 kB\nMemFree:  10 kB\nMemAvailable:     262144 kB\n";
        CHECK_EQ(PortMemInfoField(text, "MemTotal:"), 3794L);
        CHECK_EQ(PortMemInfoField(text, "MemAvailable:"), 256L);
        CHECK_EQ(PortMemInfoField(text, "SwapTotal:"), -1L);
        CHECK_EQ(PortMemInfoField("MemTotal: kB\n", "MemTotal:"), -1L);
        CHECK_EQ(PortMemInfoField(0, "MemTotal:"), -1L);
    }

    return gtaind_test::Finish("mem_policy");
}
