// v1.1.0 (56) P02 (REG-226..229): the virtual user32.dll (win32_virtual.h): LoadLibrary's name rules, only three
// functions found, the key answers, GetKeyboardState's buffer; the PC bridge's __stdcall shape (pop 0) with the real
// pc_compat_bridge.cpp; and the wiring in cleo.cpp (0AA2-0AA4, the caller's latch) and pc_compat_game.cpp.
// BUILD-WITH: pc_compat_bridge.cpp
#include "harness.h"

#include "pc_compat_bridge.h"
#include "win32_virtual.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <set>
#include <string>

namespace
{

using namespace win32_virtual;

std::string ReadFile(const std::string &path)
{
    std::string text;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return text;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        for (size_t i = 0; i < n; i++)
            if (buf[i] != '\r')
                text += buf[i];
    fclose(f);
    return text;
}

std::string Platform(const char *name)
{
    const char *root = getenv("GTAIND_PLATFORM_SRC");
    return ReadFile(std::string(root ? root : ".") + "/" + name);
}

std::set<int> gDown;
bool Down(int vk, void *)
{
    return gDown.count(vk) != 0;
}

int gLogLines;
void QuietLog(const char *)
{
    gLogLines++;
}

// a stand-in for pc_compat_game.cpp's CallGetAsyncKeyState
int gCalls;
bool AsyncKeyState(uint32_t, const uint32_t *args, int count, uint32_t *result)
{
    gCalls++;
    if (count != 1)
        return false;
    *result = KeyState(Down(KeyOf(args[0]), NULL));
    return true;
}

bool KeyboardState(uint32_t, const uint32_t *args, int count, uint32_t *result)
{
    *result = 0;
    if (count != 1)
        return false;
    uint32_t room = (uint32_t)kKeyboardStateBytes;
    uint8_t *out = (uint8_t *)PcBridgeResolve(args[0], &room, true);
    if (!out || room < (uint32_t)kKeyboardStateBytes)
        return true;
    FillKeyboardState(out, Down, NULL);
    *result = 1;
    return true;
}

void TestNames()
{
    CASE("0AA2: allowlisted virtual libraries only (case, no extension, a path)", "REG-226");
    CHECK(LibraryHandle("user32.dll") == kUser32);
    CHECK(LibraryHandle("USER32.DLL") == kUser32);
    CHECK(LibraryHandle("User32") == kUser32);
    CHECK(LibraryHandle("C:\\Windows\\System32\\user32.dll") == kUser32);
    CHECK(LibraryHandle("system32/user32.dll") == kUser32);
    CHECK(LibraryHandle("kernel32.dll") == kKernel32);
    CHECK(LibraryHandle("scripts\\MODLOADER.asi") == kModLoader);
    CHECK(LibraryHandle("MOONLoader.ASI") == kMoonLoader);
    CHECK(IsLibrary(kMoonLoader) && IsLibrary(kModLoader) && !IsLibrary(kLoaderVersion));
    CHECK(ProcAddress(kModLoader, "GetLoaderVersion") == kLoaderVersion);
    CHECK(ProcAddress(kModLoader, "GetPluginData") == 0);
    CHECK(ProcAddress(kMoonLoader, "GetLoaderVersion") == 0);
    CHECK(LibraryHandle("MoonLoader.asi.bak") == 0);
    uint8_t abi[4] = {9,9,9,9};
    CHECK(!LoaderVersion(abi, NULL, abi+2) && abi[0] == 9 && abi[2] == 9);
    CHECK(LoaderVersion(abi, abi+1, abi+2));
    CHECK(abi[0] == 0 && abi[1] == 2 && abi[2] == 4 && abi[3] == 9);
    CHECK(LibraryHandle("scripts\\CLEO.asi") == kCleo);
    CHECK(LibraryHandle("CLEO.asi") == kCleo && LibraryHandle("CLEO.asi.bak") == 0);
    CHECK(IsLibrary(kCleo) && IsLibrary(kKernel32) && !IsLibrary(kTickCount));
    CHECK(ProcAddress(kCleo, "_CLEO_GetVersion@0") == kCleoVersion);
    CHECK(ProcAddress(kCleo, "GetTickCount") == 0);
    CHECK(ProcAddress(kKernel32, "GetTickCount") == kTickCount);
    CHECK(ProcAddress(kKernel32, "LoadLibraryA") == 0);
    CHECK(kScriptAbi == 0x04040000u && TickMillis(123456789u) == 123u);
    CHECK(TickMillis(((uint64_t)0xFFFFFFFFu + 3) * 1000000u) == 2);
    CHECK(LibraryHandle("user32.dl") == 0);
    CHECK(LibraryHandle("user32.dll ") == 0);
    CHECK(LibraryHandle("xuser32.dll") == 0);
    CHECK(LibraryHandle("user32.dllx") == 0);
    CHECK(LibraryHandle("") == 0);
    CHECK(LibraryHandle("C:\\") == 0);
    CHECK(LibraryHandle(NULL) == 0);
    CHECK(IsLibrary(kUser32) && !IsLibrary(0) && !IsLibrary(kGetAsyncKeyState));

    CASE("0AA4: three functions by their exact names; another, or another handle, is 0", "REG-226");
    CHECK(ProcAddress(kUser32, "GetAsyncKeyState") == kGetAsyncKeyState);
    CHECK(ProcAddress(kUser32, "GetKeyState") == kGetKeyState);
    CHECK(ProcAddress(kUser32, "GetKeyboardState") == kGetKeyboardState);
    CHECK(ProcAddress(kUser32, "getasynckeystate") == 0);  // GetProcAddress is case-sensitive
    CHECK(ProcAddress(kUser32, "MessageBoxA") == 0);
    CHECK(ProcAddress(kUser32, "GetAsyncKeyStateX") == 0);
    CHECK(ProcAddress(kUser32, "") == 0);
    CHECK(ProcAddress(kUser32, NULL) == 0);
    CHECK(ProcAddress(0, "GetAsyncKeyState") == 0);
    CHECK(ProcAddress(0x12345678u, "GetKeyState") == 0);
    // the synthetic window is one the PC bridge does not use
    CHECK(kUser32 >= PCB_IMAGE_END && kWindowEnd <= PCB_HEAP_BASE);
    CHECK(InWindow(kUser32) && InWindow(kGetKeyboardState) && !InWindow(kWindowEnd) && !InWindow(PCB_HEAP_BASE));
    CHECK(kGetAsyncKeyState != kGetKeyState && kGetKeyState != kGetKeyboardState && kUser32 != kGetAsyncKeyState);
}

void TestAnswers()
{
    CASE("the answers: SHORT high bit sign-extended, bit 0 clear; GetKeyboardState 0x80 bytes", "REG-227");
    CHECK(KeyState(true) == 0xFFFF8000u);
    CHECK(KeyState(false) == 0);
    CHECK((KeyState(true) & 0x8000u) != 0 && (int)KeyState(true) < 0 && (KeyState(true) & 1u) == 0);
    CHECK((short)(KeyState(true) & 0xFFFF) == (short)0x8000);
    CHECK(KeyOf(0x41) == 0x41 && KeyOf(0x141) == 0x41 && KeyOf(0xFFFFFF0Du) == 0x0D);
    uint8_t buf[kKeyboardStateBytes];
    memset(buf, 0xEE, sizeof(buf));
    gDown.clear();
    gDown.insert(0x41);
    gDown.insert(0xA0);
    gDown.insert(0xFF);
    FillKeyboardState(buf, Down, NULL);
    int set = 0;
    for (int i = 0; i < kKeyboardStateBytes; i++)
        if (buf[i])
            set++;
    CHECK(set == 3);
    CHECK(buf[0x41] == 0x80 && buf[0xA0] == 0x80 && buf[0xFF] == 0x80 && buf[0x42] == 0 && buf[0] == 0);
    memset(buf, 0xEE, sizeof(buf));
    FillKeyboardState(buf, NULL, NULL);
    bool clear = true;
    for (int i = 0; i < kKeyboardStateBytes; i++)
        if (buf[i])
            clear = false;
    CHECK(clear);
}

void TestBridge()
{
    CASE("the PC bridge calls a __stdcall native with pop 0 only, and checks the argument count", "REG-228");
    {
        int32_t locals[34] = {0}, other[34] = {0};
        uint32_t lv = PcBridgeMap(locals, sizeof(locals), true, locals);
        uint32_t mem = PcBridgeAlloc(4096, locals);
        int32_t index = ((int32_t)mem - (int32_t)lv) / 4;
        CHECK(lv && mem && index < -65536);
        for (int i = 0; i < 1024; ++i) {
            int32_t *v = (int32_t *)PcBridgeLocalArray(locals, locals, 0, index+i, 1);
            CHECK(v != NULL);
            if (v) *v = i;
        }
        uint32_t n = 4;
        void *last = PcBridgeResolve(mem + 4092, &n, false);
        CHECK(last && *(int32_t *)last == 1023);
        CHECK(PcBridgeLocalArray(locals, locals, 1023, index, 1) == last);
        CHECK(!PcBridgeLocalArray(other, locals, 0, index, 1));
        CHECK(!PcBridgeLocalArray(locals, locals, 1024, index, 1));
        CHECK(!PcBridgeLocalArray(locals, locals, 0, 0x7FFFFFFF, 4));
        CHECK(!PcBridgeLocalArray(locals, locals, 1023, index/4, 4));
        CHECK(!PcBridgeLocalArray(locals, locals, 0, index-1, 1));
        CHECK(PcBridgeFree(mem));
        CHECK(!PcBridgeLocalArray(locals, locals, 0, index, 1));
        CHECK(PcBridgeAlloc(4096, other) == mem);
        CHECK(!PcBridgeLocalArray(locals, locals, 0, index, 1));
        PcBridgeResetOwner(locals);
        PcBridgeResetOwner(other);
    }
    PcBridgeSetLog(QuietLog);
    PcBridgeAddStdcallNative(kGetAsyncKeyState, 1, AsyncKeyState, "user32!GetAsyncKeyState");
    gDown.clear();
    gDown.insert(0x20);
    uint32_t args[1] = {0x20};
    uint32_t result = 7;
    gCalls = 0;
    CHECK(PcBridgeCall(kGetAsyncKeyState, false, 0, args, 1, 0, &result) && result == 0xFFFF8000u && gCalls == 1);
    args[0] = 0x21;
    CHECK(PcBridgeCall(kGetAsyncKeyState, false, 0, args, 1, 0, &result) && result == 0 && gCalls == 2);
    // a cdecl pop (the script's mistake for a Windows function) is not the verified shape
    result = 7;
    int logged = gLogLines;
    CHECK(!PcBridgeCall(kGetAsyncKeyState, false, 0, args, 1, 1, &result) && result == 0 && gCalls == 2);
    CHECK(gLogLines > logged);  // said, not silently answered
    CHECK(!PcBridgeCall(kGetAsyncKeyState, false, 0, args, 0, 0, &result) && gCalls == 2);
    CHECK(!PcBridgeCall(kGetAsyncKeyState, false, 0, args, 2, 0, &result) && gCalls == 2);
    CHECK(!PcBridgeCall(kGetAsyncKeyState, true, 0, args, 1, 0, &result) && gCalls == 2);  // not a method
    // an address nothing was registered at
    CHECK(!PcBridgeCall(kGetKeyState + 4, false, 0, args, 1, 0, &result) && result == 0);
    // a cdecl native keeps its pop = count rule
    PcBridgeAddNative(0x00401000u, false, 0, 1, AsyncKeyState, "cdecl stand-in");
    args[0] = 0x20;
    CHECK(PcBridgeCall(0x00401000u, false, 0, args, 1, 1, &result) && result == 0xFFFF8000u);
    CHECK(!PcBridgeCall(0x00401000u, false, 0, args, 1, 0, &result));

    CASE("GetKeyboardState writes 256 bytes of script memory, or answers FALSE", "REG-228");
    PcBridgeAddStdcallNative(kGetKeyboardState, 1, KeyboardState, "user32!GetKeyboardState");
    static int owner;
    uint32_t at = PcBridgeAlloc(256, &owner);
    CHECK(at != 0);
    gDown.clear();
    gDown.insert(0x0D);
    args[0] = at;
    CHECK(PcBridgeCall(kGetKeyboardState, false, 0, args, 1, 0, &result) && result == 1);
    uint32_t v = 0;
    CHECK(PcBridgeRead(at + 0x0D, 1, &v) && v == 0x80);
    CHECK(PcBridgeRead(at + 0x0E, 1, &v) && v == 0);
    uint32_t small = PcBridgeAlloc(16, &owner);
    args[0] = small;
    CHECK(PcBridgeCall(kGetKeyboardState, false, 0, args, 1, 0, &result) && result == 0);
    args[0] = 0x12345678u;
    CHECK(PcBridgeCall(kGetKeyboardState, false, 0, args, 1, 0, &result) && result == 0);
    args[0] = 0;
    CHECK(PcBridgeCall(kGetKeyboardState, false, 0, args, 1, 0, &result) && result == 0);
    PcBridgeResetOwner(&owner);
}

void TestWiring()
{
    CASE("cleo.cpp: 0AA2-0AA4 go to the virtual library, a call carries its script's slot, nothing faked", "REG-229");
    std::string cleo = Platform("cleo.cpp");
    std::string game = Platform("pc_compat_game.cpp");
    CHECK(game.find("PcBridgeAddNative(win32_virtual::kLoaderVersion, false, 0, 3, CallLoaderVersion") != std::string::npos);
    CHECK(game.find("PcBridgeResolve(args[i], &length, true)") != std::string::npos);
    CHECK(game.find("PcBridgeAddStdcallNative(win32_virtual::kCleoVersion, 0, CallCleoVersion") != std::string::npos);
    CHECK(game.find("PcBridgeAddStdcallNative(win32_virtual::kTickCount, 0, CallTickCount") != std::string::npos);
    std::string bridge = Platform("pc_compat_bridge.cpp");
    std::string input = Platform("cleo_input.cpp");
    size_t sw = cleo.find("    case 0x0AA2:\n    case 0x0AA3:\n    case 0x0AA4:\n        // v1.1.0 (56) P02");
    CHECK(sw != std::string::npos);
    CHECK(cleo.find("return LibraryCommand(ctx, script, opcode);", sw) != std::string::npos);
    size_t lib = cleo.find("bool LibraryCommand(Context &ctx, CRunningScript *script, Int32 opcode)");
    size_t libEnd = cleo.find("\n}\n", lib);
    CHECK(lib != std::string::npos && libEnd != std::string::npos);
    std::string body = lib == std::string::npos ? std::string() : cleo.substr(lib, libEnd - lib);
    // 0AA2: an unknown library stops the script; a known one sets the handle and the condition
    size_t unknown = body.find("if (!handle)");
    CHECK(unknown != std::string::npos && body.find("return false;", unknown) < body.find("SetResult(script", unknown));
    CHECK(body.find("SetResult(script, (Int32)handle);\n        SetCondition(script, true);") != std::string::npos);
    // 0AA3: only our handle is freed quietly
    CHECK(body.find("if (win32_virtual::IsLibrary(handle))\n            return true;") != std::string::npos);
    // 0AA4: name first, then the handle; a missing function is 0 and false (as GetProcAddress)
    size_t name = body.find("char name[128];");
    size_t handle = body.find("uint32_t handle = (uint32_t)ParamInt(script);", name);
    CHECK(name != std::string::npos && handle != std::string::npos);
    CHECK(body.find("SetResult(script, (Int32)address);\n    SetCondition(script, address != 0);") != std::string::npos);
    CHECK(body.find("SetCondition(script, true);", name) == std::string::npos);
    // the caller's slot around the bridge call, cleared after
    size_t set = cleo.find("PortCleoSetCallerSlot(ctx.thread ? (int)(ctx.thread - gThreads) : -1);");
    size_t call = cleo.find("PcBridgeCall(address, method, self, arguments, (int)count, (int)pop, &result);", set);
    size_t clear = cleo.find("PortCleoSetCallerSlot(-1);", call);
    CHECK(set != std::string::npos && call != std::string::npos && clear != std::string::npos);
    CHECK(call - set < 160 && clear - call < 120);
    // the game scripts' path (main.scm) is as before: read past, 0 and false
    CHECK(cleo.find("bool SkipPointerCommand(External *external, CRunningScript *script, int opcode)") !=
          std::string::npos);
    // the natives: __stdcall, one argument, the caller's latch
    CHECK(game.find("PcBridgeAddStdcallNative(win32_virtual::kGetAsyncKeyState, 1, CallGetAsyncKeyState, "
                    "\"user32!GetAsyncKeyState\");") != std::string::npos);
    CHECK(game.find("PcBridgeAddStdcallNative(win32_virtual::kGetKeyState, 1, CallGetKeyState, "
                    "\"user32!GetKeyState\");") != std::string::npos);
    CHECK(game.find("PcBridgeAddStdcallNative(win32_virtual::kGetKeyboardState, 1, CallGetKeyboardState, "
                    "\"user32!GetKeyboardState\");") != std::string::npos);
    CHECK(game.find("return PortCleoIsVirtualKeyDownForCaller(vk) != 0;") != std::string::npos);
    CHECK(input.find("return gCallerSlot >= 0 ? PortCleoIsVirtualKeyDownFor(gCallerSlot, vk) : "
                     "PortCleoIsVirtualKeyDown(vk);") != std::string::npos);
    CHECK(input.find("gCallerSlot = slot >= 0 && slot < key_state::kSlots ? slot : -1;") != std::string::npos);
    CHECK(bridge.find("int wantedPop = native.method || native.calleePops ? 0 : native.count;") != std::string::npos);
}

}  // namespace

int main()
{
    TestNames();
    TestAnswers();
    TestBridge();
    TestWiring();
    return gtaind_test::Finish("win32_input");
}
