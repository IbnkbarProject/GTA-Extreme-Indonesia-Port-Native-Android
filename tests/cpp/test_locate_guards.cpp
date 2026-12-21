// P01 (REG-102): the LOCATE_* commands test their handle before reading it (port.log 17 Dec: [1]bukit+0x16, 00FE on
// $PLAYER_ACTOR before the actor existed). The commands are the game's own (script5.cpp), so this reads the source:
// in each, a PLATFORM_LINUX block that returns FALSE for a NULL pointer sits between the pool lookup and the first
// dereference, and the PC code (#else-free: the block only adds) is untouched.
#include "harness.h"

#include <stdio.h>
#include <stdlib.h>
#include <string>

namespace
{

std::string ReadAll(const char *path)
{
    std::string out;
    FILE *f = fopen(path, "rb");
    if (!f)
        return out;
    char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
        out.append(buf, n);
    fclose(f);
    std::string clean;
    for (size_t i = 0; i < out.size(); ++i)
        if (out[i] != '\r')
            clean += out[i];
    return clean;
}

// the body of `name` (to the next function of the class)
std::string Function(const std::string &src, const char *name)
{
    size_t a = src.find(std::string("void CRunningScript::") + name + "(");
    if (a == std::string::npos)
        return std::string();
    size_t b = src.find("void CRunningScript::", a + 10);
    return src.substr(a, b == std::string::npos ? std::string::npos : b - a);
}

// the guard follows `lookup` and comes before the first "->" of `var`
bool Guarded(const std::string &body, const char *lookup, const char *cond, const char *var)
{
    size_t at = body.find(lookup);
    if (at == std::string::npos)
        return false;
    std::string guard = std::string("#if defined(PLATFORM_LINUX)");
    size_t g = body.find(guard, at);
    size_t test = body.find(std::string("if (") + cond + ")", at);
    size_t flag = body.find("UpdateCompareFlag(FALSE);\n        return;", at);
    size_t end = body.find("#endif", at);
    size_t deref = body.find(std::string(var) + "->", at);
    return g != std::string::npos && test != std::string::npos && flag != std::string::npos &&
           end != std::string::npos && deref != std::string::npos && g < test && test < flag && flag < end &&
           end < deref;
}

}  // namespace

int main()
{
    // the game's source tree: tests/tools/run_all.py sets it (a mutation's copy, or the repository's src/)
    const char *root = getenv("GTAIND_GAME_SRC");
    std::string src = ReadAll((std::string(root ? root : "src") + "/Game/Control/script5.cpp").c_str());
    CASE("script5.cpp is readable (GTAIND_GAME_SRC)", "REG-102");
    CHECK(src.size() > 10000);

    CASE("00FE LOCATE_CHAR_*: NULL ped is not in the area", "REG-102");
    CHECK(Guarded(Function(src, "LocateCharCommand"), "pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);",
                  "pPed == NULL", "pPed"));
    CASE("LOCATE_CHAR_ANY_MEANS_CHAR: either ped NULL", "REG-102");
    CHECK(Guarded(Function(src, "LocateCharCharCommand"), "pTargetPed = CPools::GetPedPool().GetAt(ScriptParams[1]);",
                  "pFirstPed == NULL || pTargetPed == NULL", "pFirstPed"));
    CASE("LOCATE_CHAR_*_CAR: ped or vehicle NULL", "REG-102");
    CHECK(Guarded(Function(src, "LocateCharCarCommand"),
                  "pTargetVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[1]);",
                  "pFirstPed == NULL || pTargetVehicle == NULL", "pFirstPed"));
    CASE("LOCATE_CHAR_*_OBJECT: ped or object NULL", "REG-102");
    CHECK(Guarded(Function(src, "LocateCharObjectCommand"),
                  "pTargetObj = CPools::GetObjectPool().GetAt(ScriptParams[1]);",
                  "pFirstPed == NULL || pTargetObj == NULL", "pFirstPed"));
    CASE("LOCATE_OBJECT_*: NULL object", "REG-102");
    CHECK(Guarded(Function(src, "LocateObjectCommand"), "pObj = CPools::GetObjectPool().GetAt(ScriptParams[0]);",
                  "pObj == NULL", "pObj"));
    CASE("v53's LOCATE_CAR guard stays", "REG-005,REG-102");
    CHECK(Guarded(Function(src, "LocateCarCommand"), "pVehicle = CPools::GetVehiclePool().GetAt(ScriptParams[0]);",
                  "pVehicle == NULL", "pVehicle"));
    CASE("parameters are collected before the guard (PCPointer stays in step)", "REG-102,REG-007");
    {
        std::string body = Function(src, "LocateCharCommand");
        size_t lookup = body.find("pPed = CPools::GetPedPool().GetAt(ScriptParams[0]);");
        CHECK(lookup != std::string::npos);
        // the handle is read from the collected parameters, and the guard returns only after all of them were read
        CHECK(body.find("CollectParameters(8);") < lookup);
        CHECK(body.find("CollectParameters(6);") < lookup);
        CHECK(lookup < body.find("pPed == NULL"));
    }
    return gtaind_test::Finish("locate_guards");
}
