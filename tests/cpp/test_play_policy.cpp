// REG-060 Native ASI loading, REG-061 Windows ASI handling, REG-014/015/019 DYOM editor / cutscene detection helpers.
// Production header: play_policy.h.
#include "harness.h"
#include "play_policy.h"

namespace {

void Elf(unsigned char *h, int cls, int machine)
{
    memset(h, 0, 20);
    h[0] = 127;
    h[1] = 'E';
    h[2] = 'L';
    h[3] = 'F';
    h[4] = (unsigned char)cls;
    h[5] = 1;
    h[18] = (unsigned char)machine;
}

}  // namespace

int main()
{
    CASE("Windows PE .asi is refused with its own reason", "REG-061");
    {
        unsigned char h[64];
        memset(h, 0, sizeof(h));
        h[0] = 'M';
        h[1] = 'Z';
        const char *why = PortPluginError(h, sizeof(h), true, true);
        CHECK(why != 0 && strstr(why, "Windows PE") != 0);
    }

    CASE("ARM64 ELF accepted on a 64-bit ARM process, ARMv7 ELF on 32-bit", "REG-060,REG-069");
    {
        unsigned char h[20];
        Elf(h, 2, 183);
        CHECK(PortPluginError(h, 20, true, true) == 0);
        Elf(h, 1, 40);
        CHECK(PortPluginError(h, 20, false, true) == 0);
    }

    CASE("wrong class or machine is refused; short or non-ELF data is refused", "REG-060,REG-069");
    {
        unsigned char h[20];
        Elf(h, 1, 40);
        CHECK(PortPluginError(h, 20, true, true) != 0);
        Elf(h, 2, 62);  // x86-64
        CHECK(PortPluginError(h, 20, true, true) != 0);
        Elf(h, 2, 183);
        CHECK(PortPluginError(h, 10, true, true) != 0);
        h[0] = 0;
        CHECK(PortPluginError(h, 20, true, true) != 0);
    }

    CASE("DYOM help box: only a permanent active help counts (v46 false editor)", "REG-015,REG-019");
    {
        CHECK(PortDyomHelpActive(1, 1, true, "CUTHLP"));
        CHECK(!PortDyomHelpActive(1, 1, false, "DYOMIN1"));
        CHECK(!PortDyomHelpActive(0, 1, true, "CUTHLP"));
        CHECK(!PortDyomHelpActive(1, 1, true, ""));
        CHECK(!PortDyomHelpActive(1, 1, true, 0));
    }

    CASE("cleanup LoadScene only on the main map with streaming and nothing over it", "REG-074");
    {
        CHECK(PortCleanupLoadDue(true, true, false, false, false, false));
        CHECK(!PortCleanupLoadDue(true, false, false, false, false, false));
        CHECK(!PortCleanupLoadDue(true, true, true, false, false, false));
        CHECK(!PortCleanupLoadDue(true, true, false, false, true, false));
        CHECK(!PortCleanupLoadDue(false, true, false, false, false, false));
    }

    CASE("default pad bindings kept unless the settings file bound a button", "REG-045,REG-046");
    {
        CHECK(PortKeepDefaultPadBindings(false, false, 0));
        CHECK(PortKeepDefaultPadBindings(true, false, 3));
        CHECK(PortKeepDefaultPadBindings(true, true, 0));
        CHECK(!PortKeepDefaultPadBindings(true, true, 2));
    }

    return gtaind_test::Finish("play_policy");
}
