// P05b (REG-127, REG-130, REG-134): how cleo.cpp reaches the CLEO+ / NewOpcodes dispatcher. The existing commands keep
// priority (the dispatcher sits in default: only), a game script (main.scm, MPACK5/9, DYOM) is not turned away
// wholesale, 0A9D READ_FILE keeps its three operands, resources die with their script, and the game binding makes no
// pointer from a script value. Reads the platform sources the suite was built from (GTAIND_PLATFORM_SRC).
#include "harness.h"

#include <stdio.h>
#include <stdlib.h>

#include <string>

static std::string Source(const char *name)
{
    const char *root = getenv("GTAIND_PLATFORM_SRC");
    std::string path = std::string(root ? root : ".") + "/" + name, text;
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return text;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        text.append(buf, n);
    fclose(f);
    std::string out;
    for (size_t i = 0; i < text.size(); i++)
        if (text[i] != '\r')
            out += text[i];
    return out;
}

static std::string Between(const std::string &s, const char *from, const char *to)
{
    size_t a = s.find(from);
    if (a == std::string::npos)
        return "";
    size_t b = s.find(to, a + 1);
    return s.substr(a, b == std::string::npos ? std::string::npos : b - a);
}

static int Count(const std::string &s, const char *what)
{
    int n = 0;
    for (size_t at = s.find(what); at != std::string::npos; at = s.find(what, at + 1))
        n++;
    return n;
}

int main()
{
    const size_t npos = std::string::npos;
    std::string cleo = Source("cleo.cpp");
    std::string handlers = Source("cleo_ext_handlers.cpp");
    std::string plus = Source("cleo_plus.cpp");

    CASE("RZL polling 0AD2 consumes one player and always returns one ped handle and a condition", "REG-134");
    {
        const std::string target = Between(Source("cleo.cpp"), "case 0x0AD2:", "case 0x0AD3:");
        CHECK(target.find("ParamInt(script)") != std::string::npos);
        CHECK(target.find("index >= 0 && index < WORLD_MAX_PLAYERS") != std::string::npos);
        CHECK(target.find("GetWeaponLockOnTarget()") != std::string::npos);
        CHECK(target.find("GetIsTypePed()") != std::string::npos);
        CHECK(target.find("m_pMouseLockOnRecruitPed") != std::string::npos);
        CHECK(target.find("CPools::GetPedRef(target)") != std::string::npos);
        CHECK(target.find("SetResult(script, ref);") < target.find("SetCondition(script, ref != -1);"));
        CHECK(target.find("SetCondition(script, ref != -1);") < target.find("return true;"));
        CHECK(target.find("return false;") == std::string::npos);
    }
    CASE("the dispatcher is called once, from HandleOpcode's default:, after every existing case", "REG-130");
    {
        CHECK(!cleo.empty());
        std::string handle = Between(cleo, "bool HandleOpcode(Context &ctx, CRunningScript *script, Int32 opcode)",
                                     "\n}\n");
        CHECK(Count(cleo, "cleo_ext::Dispatch(") == 1);
        size_t def = handle.find("\n    default:");
        size_t dispatch = handle.find("cleo_ext::Dispatch(");
        size_t lastCase = handle.rfind("\n    case ");
        CHECK(def != npos && dispatch != npos && lastCase != npos);
        CHECK(lastCase < def && def < dispatch);
        CHECK(handle.find("\n    case ", def + 1) == npos);  // nothing after default: may get ahead of it
        // done goes on, unsupported takes the existing stop / park path, anything else is cleo.cpp's own refusal
        std::string tail = handle.substr(dispatch);
        size_t done = tail.find("if (outcome == cleo_ext::kDone)\n            return true;");
        size_t refused = tail.find("NoteExtensionUnsupported(ctx, script, opcode, why);");
        CHECK(done != npos && refused != npos && done < refused);
        CHECK(tail.find("return false;", refused) < tail.find("not implemented; script stopped"));
        CHECK(tail.find("(const void *)ctx.thread") == npos || handle.find("(const void *)ctx.thread") < dispatch);
        CHECK(handle.find("cleo_ext::Call call = {io, PortCleoExtEngine(), gExtLists, (const void *)ctx.thread};")
              != npos);
    }

    CASE("a game script is never turned away wholesale: its commands go through HandleOpcode like a CLEO thread's",
         "REG-127");
    {
        std::string process = Between(cleo, "extern \"C\" signed char PortCleoProcessOpcode(", "\n}\n");
        std::string external = Between(process, "if (!thread)", "\n    }\n");
        CHECK(!external.empty());
        size_t skip = external.find("SkipPointerCommand(external, script, command)");
        size_t ctx = external.find("Context ctx = {external, NULL, external->name};");
        size_t run = external.find("HandleOpcode(ctx, script, command)");
        CHECK(skip != npos && ctx != npos && run != npos && skip < ctx && ctx < run);
        CHECK(external.find("cleo_ext") == npos);  // no extension check ahead of the existing path
        CHECK(external.find("0x0A8C") == npos && external.find("0x0B20") == npos);
    }

    CASE("0A9D READ_FILE (MPACK5 x6, MPACK9 x1): its own case, handle and size read, then the buffer variable",
         "REG-127");
    {
        std::string handle = Between(cleo, "bool HandleOpcode(Context &ctx, CRunningScript *script, Int32 opcode)",
                                     "\n}\n");
        std::string read = Between(handle, "\n    case 0x0A9D:", "\n    case 0x0A9F");
        CHECK(!read.empty());
        CHECK(handle.find("\n    case 0x0A9D:") < handle.find("\n    default:"));
        size_t h = read.find("Int32 handle = ParamInt(script);");
        size_t s = read.find("Int32 size = ParamInt(script);");
        size_t imm = read.find("PcBridgeResolve((uint32_t)ParamInt(script), &room, !write)");
        size_t var = read.find("buffer = script->GetPointerToScriptVariable(SCOPE_LOCAL);");
        CHECK(h != npos && s != npos && imm != npos && var != npos);
        CHECK(h < s && s < imm && imm < var);
        CHECK(Count(read, "ParamInt(script)") == 3);  // the immediate form's third; the variable form reads 2 + var
        CHECK(read.find("OpenFileBySlot(ctx.state, handle)") != npos);  // a game script's own file slots
        CHECK(read.find("ctx.thread->") == npos);
    }

    CASE("NEEDS_THREAD is refused before the handler runs; a game script makes no owner", "REG-130");
    {
        std::string dispatch = Between(handlers, "Outcome Dispatch(int id, Call &call, const char **why)", "\n}\n");
        size_t thread = dispatch.find("if (rows[0].context == NEEDS_THREAD && !call.owner)");
        size_t run = dispatch.find("rows[0].handler(call);");
        size_t unsupported = dispatch.find("rows[i].status == UNSUPPORTED");
        CHECK(thread != npos && run != npos && unsupported != npos);
        CHECK(unsupported < thread && thread < run);
        CHECK(dispatch.find("needs_cleo_thread") != npos);
    }

    CASE("lists die with their script and with the game: StopThread and PortCleoReset release them", "REG-134");
    {
        std::string stop = Between(cleo, "void StopThread(Thread *thread)", "\n}\n");
        CHECK(stop.find("gExtLists.ReleaseOwner(thread);") != npos);
        std::string reset = Between(cleo, "extern \"C\" void PortCleoReset()", "\n}\n");
        CHECK(reset.find("gExtLists.ReleaseOwner(NULL);") != npos);
        CHECK(reset.find("gExtLogged.clear();") != npos);
    }

    CASE("the game binding: entities only from their pools, no script value made a pointer, no call by address",
         "REG-134");
    {
        CHECK(!plus.empty());
        CHECK(plus.find("reinterpret_cast") == npos);
        CHECK(plus.find("PcBridge") == npos);
        CHECK(plus.find("(void *)") == npos && plus.find("uintptr_t") == npos);
        CHECK(Count(plus, "GetAt(handle)") == 6);
        CHECK(plus.find("HasDamageManager(vehicle)") != npos);
        CHECK(Count(plus, "static_cast<CAutomobile *>(vehicle)") == 2);
        // each cast sits behind the damage manager check of the same function
        std::string get = Between(plus, "bool LightDamaged(int handle, int light)", "\n    }\n");
        CHECK(get.find("!HasDamageManager(vehicle)") < get.find("static_cast<CAutomobile *>"));
        std::string set = Between(plus, "void SetLightDamaged(int handle, int light, bool damaged)", "\n    }\n");
        CHECK(set.find("!HasDamageManager(vehicle)") < set.find("static_cast<CAutomobile *>"));
    }

    CASE("an unsupported line is rate-limited and says what, where, why", "REG-130");
    {
        std::string note = Between(cleo, "void NoteExtensionUnsupported(", "\n}\n");
        CHECK(note.find("gExtLogged.size() < 512 && gExtLogged.insert(key).second") != npos);
        CHECK(note.find("[cleo-ext] script=%s offset=%u opcode=%04X name=%s extension=%s status=unsupported "
                        "reason=%s") != npos);
        CHECK(note.find("if (ctx.thread)") < note.find("ctx.thread->path"));
    }

    return gtaind_test::Finish("cleo_ext_wiring");
}
