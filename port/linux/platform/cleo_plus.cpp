#include "pool_controls.h"
// v1.1.0 (55) P05b: the game side of the CLEO+ / NewOpcodes compatible commands (cleo_ext_logic.h). Every entity
// comes from its pool by handle (GetAt answers NULL for a free or stale slot); no PC address is ever made a pointer,
// no function is called by address. The handlers (cleo_ext_handlers.cpp) decide what to read and write; this file
// only reads and writes the engine's own fields and functions.
#include "cleo_ext_logic.h"
#include "cleo_input.h"  // v1.1.0 (56) P02: IS_KEY_JUST_PRESSED

#include <sys/time.h>
#include <time.h>

#include "Animation/CutsceneMgr.h"
#include "Control/script.h"
#include "Core/Camera.h"
#include "Core/Clock.h"
#include "Core/General.h"
#include "Core/Pad.h"
#include "Core/Pools.h"
#include "Core/Timer.h"
#include "ModelInfo/VehicleModelInfo.h"
#include "Objects/CutsceneObject.h"  // the object pool's slot size (Pools.h), as cleo.cpp
#include "Objects/Object.h"
#include "Peds/Ped.h"
#include "Peds/copped.h"  // the ped pool's slot size (Pools.h), as cleo.cpp
#include "Renderer/pointlights.h"
#include "Renderer/weather.h"
#include "Vehicles/Automobile.h"
#include "Vehicles/Heli.h"  // the vehicle pool's slot size on 32-bit targets (Pools.h: CPool<CVehicle, CHeli>)

namespace
{

// CAutomobile and the classes built on it (CHeli, CPlane, CTrailer, CMonsterTruck, CQuadBike) have a CDamageManager;
// a bike, BMX, boat or train has none
bool HasDamageManager(CVehicle *vehicle)
{
    switch (vehicle->GetVehicleType())
    {
    case VEHICLE_TYPE_CAR:
    case VEHICLE_TYPE_MONSTERTRUCK:
    case VEHICLE_TYPE_QUADBIKE:
    case VEHICLE_TYPE_HELI:
    case VEHICLE_TYPE_PLANE:
    case VEHICLE_TYPE_TRAILER:
        return true;
    default:
        return false;
    }
}

class GameEngine : public cleo_ext::Engine
{
public:
    bool Ped(int handle, cleo_ext::PedView &out)
    {
        CPed *ped = CPools::GetPedPool().GetAt(handle);
        if (!ped)
            return false;
        const CVector &pos = ped->GetPosition();
        out.x = pos.x, out.y = pos.y, out.z = pos.z;
        out.health = ped->m_nHealth;
        out.maxHealth = ped->m_nMaxHealth;
        out.pedState = (int)ped->GetPedState();
        out.moveState = (int)ped->m_eMoveState;
        out.randomSeed = (int)ped->RandomSeed;
        int slot = ped->m_nCurrentWeapon;
        bool valid = slot >= 0 && slot < NUM_WEAPON_SLOTS;
        out.weaponState = valid ? (int)ped->m_WeaponSlots[slot].m_eState : 0;
        out.weaponClip = valid ? (int)ped->m_WeaponSlots[slot].m_nAmmoInClip : 0;
        out.onFire = ped->m_pFire != NULL;
        return true;
    }

    bool Vehicle(int handle, cleo_ext::VehicleView &out)
    {
        CVehicle *vehicle = CPools::GetVehiclePool().GetAt(handle);
        if (!vehicle)
            return false;
        const CVector &pos = vehicle->GetPosition();
        out.x = pos.x, out.y = pos.y, out.z = pos.z;
        out.randomSeed = (int)vehicle->RandomSeed;
        out.gas = vehicle->GetGasPedal();
        out.brake = vehicle->GetBrakePedal();
        out.ownedByPlayer = vehicle->m_nVehicleFlags.bHasBeenOwnedByPlayer != 0;
        out.hasDamageManager = HasDamageManager(vehicle);
        return true;
    }

    bool Object(int handle, cleo_ext::ObjectView &out)
    {
        CObject *object = CPools::GetObjectPool().GetAt(handle);
        if (!object)
            return false;
        const CVector &pos = object->GetPosition();
        out.x = pos.x, out.y = pos.y, out.z = pos.z;
        out.randomSeed = (int)object->RandomSeed;
        return true;
    }

    void SetVehicleOwnedByPlayer(int handle, bool owned)
    {
        CVehicle *vehicle = CPools::GetVehiclePool().GetAt(handle);
        if (vehicle)
            vehicle->m_nVehicleFlags.bHasBeenOwnedByPlayer = owned ? 1 : 0;
    }

    bool LightDamaged(int handle, int light)
    {
        CVehicle *vehicle = CPools::GetVehiclePool().GetAt(handle);
        if (!vehicle || !HasDamageManager(vehicle) || light < 0 || light >= cleo_ext::kCarLights)
            return false;
        return static_cast<CAutomobile *>(vehicle)->Damage.GetLightStatus((eLights)light) != 0;
    }

    void SetLightDamaged(int handle, int light, bool damaged)
    {
        CVehicle *vehicle = CPools::GetVehiclePool().GetAt(handle);
        if (!vehicle || !HasDamageManager(vehicle) || light < 0 || light >= cleo_ext::kCarLights)
            return;
        static_cast<CAutomobile *>(vehicle)->Damage.SetLightStatus((eLights)light,
                                                                   damaged ? DT_LIGHT_SMASHED : DT_LIGHT_OK);
    }

    void AddLight(int type, const float pos[3], const float dir[3], float radius, float red, float green,
                  float blue, bool shadows)
    {
        CPointLights::AddLight((UInt8)type, CVector(pos[0], pos[1], pos[2]), CVector(dir[0], dir[1], dir[2]), radius,
                               red, green, blue, CPointLights::FOGEFF_OFF, shadows, NULL);
    }

    int WeatherOld() { return CWeather::OldWeatherType; }
    int WeatherNew() { return CWeather::NewWeatherType; }
    int WeatherForced() { return CWeather::ForcedWeatherType; }
    void SetWeatherNew(int type) { CWeather::NewWeatherType = (Int16)type; }
    float Rain() { return CWeather::Rain; }
    void SetRain(float value) { CWeather::Rain = value; }
    float UnderWaterness() { return CWeather::UnderWaterness; }
    int ClockHours() { return CClock::ms_nGameClockHours; }
    int ClockMinutes() { return CClock::ms_nGameClockMinutes; }
    unsigned int FrameCounter() { return CTimer::m_FrameCounter; }
    int Random100() { return CGeneral::GetRandomNumberInRange(0, 100); }
    bool CutsceneRunning() { return CCutsceneMgr::IsCutsceneRunning(); }

    // v1.1.0 (56) P02
    bool MouseWheel(bool up)
    {
        CPad *pad = CPad::GetPad(0);
        return up ? pad->GetMsWheelForward() != 0 : pad->GetMsWheelBackward() != 0;
    }

    float MouseSensitivity() { return CCamera::m_fMouseAccelHorzntl; }
    bool KeyJustPressed(int vk) {
        if (PortPoolButtonForKey(vk) >= 0 && PortPoolControlsActive()) return false;
        return PortCleoIsVirtualKeyJustPressed(vk) != 0;
    }

    bool ButtonJustPressed(int pad, int button)
    {
        if (pad == 0 && button >= 14 && button <= 17 && PortPoolControlsActive()) return false;
        // as 00E1 IS_BUTTON_PRESSED: nothing in the frame the menu was left
        if (CPad::GetPad(0)->JustOutOfFrontEnd)
            return false;
        const CPad *p = CPad::GetPad(pad);
        return PadButton(p->NewState, button) != 0 && PadButton(p->OldState, button) == 0;
    }

    bool AimPressed(int pad) { return CPad::GetPad(pad)->GetTarget() != 0; }
    int PadIdleMs(int pad) { return (int)CPad::GetPad(pad)->InputHowLongAgo(); }

    // 00E1's button numbers (script5.cpp GetPadState), the buttons only
    static int PadButton(const CControllerState &s, int button)
    {
        switch (button)
        {
        case 4: return s.LeftShoulder1;
        case 5: return s.LeftShoulder2;
        case 6: return s.RightShoulder1;
        case 7: return s.RightShoulder2;
        case 8: return s.DPadUp;
        case 9: return s.DPadDown;
        case 10: return s.DPadLeft;
        case 11: return s.DPadRight;
        case 12: return s.Start;
        case 13: return s.Select;
        case 14: return s.ButtonSquare;
        case 15: return s.ButtonTriangle;
        case 16: return s.ButtonCross;
        case 17: return s.ButtonCircle;
        case 18: return s.ShockButtonL;
        case 19: return s.ShockButtonR;
        }
        return 0;
    }

    bool OnMission()
    {
        // the variable 0180 SET_ON_MISSION_FLAG names; 0 before a script has named one
        UInt32 flag = CTheScripts::OnAMissionFlag;
        return flag && flag + sizeof(Int32) <= sizeof(CTheScripts::ScriptSpace) &&
               *(Int32 *)&CTheScripts::ScriptSpace[flag] != 0;
    }

    void LocalTime(int out[8])
    {
        struct timeval now;
        gettimeofday(&now, NULL);
        time_t seconds = now.tv_sec;
        struct tm local;
        localtime_r(&seconds, &local);
        out[0] = local.tm_year + 1900;
        out[1] = local.tm_mon + 1;
        out[2] = local.tm_wday;  // 0 = Sunday, as the PC's SYSTEMTIME
        out[3] = local.tm_mday;
        out[4] = local.tm_hour;
        out[5] = local.tm_min;
        out[6] = local.tm_sec;
        out[7] = (int)(now.tv_usec / 1000);
    }
};

}  // namespace

cleo_ext::Engine &PortCleoExtEngine()
{
    static GameEngine engine;
    return engine;
}
