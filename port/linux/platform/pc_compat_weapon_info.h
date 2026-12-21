// Portable field-by-field PC 1.0 US CWeaponInfo[NUM_WEAPON_INFOS] (0x00C8AAB8, stride 0x70) bridge helper.
// Maps verified CWeaponInfo offsets from src/Game/Weapons/WeaponInfo.h safely on both ARM32 and ARM64 (C++98).
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace pc_weapon_info
{

const uint32_t kPcBase = 0x00C8AAB8u;
const uint32_t kPcStride = 0x70u;

inline bool ReadLe(const void *field, uint32_t fieldSize, uint32_t offset, int size, uint32_t *value)
{
    if (!field || !value || (size != 1 && size != 2 && size != 4))
        return false;
    if (offset + (uint32_t)size > fieldSize)
        return false;
    const uint8_t *b = (const uint8_t *)field + offset;
    uint32_t out = 0;
    for (int i = size - 1; i >= 0; i--)
        out = (out << 8) | b[i];
    *value = out;
    return true;
}

inline bool WriteLe(void *field, uint32_t fieldSize, uint32_t offset, int size, uint32_t value)
{
    if (!field || (size != 1 && size != 2 && size != 4))
        return false;
    if (offset + (uint32_t)size > fieldSize)
        return false;
    uint8_t *b = (uint8_t *)field + offset;
    for (int i = 0; i < size; i++)
        b[i] = (uint8_t)((value >> (8 * i)) & 0xFFu);
    return true;
}

inline bool IsFiniteFloat32(uint32_t bits)
{
    float f = 0.0f;
    memcpy(&f, &bits, 4);
    return f == f && (f - f) == 0.0f;
}

template <typename WeaponInfoT>
inline bool AccessEntry(WeaponInfoT &entry, uint32_t fieldOff, int size, bool write, uint32_t *value)
{
    if (!value || (size != 1 && size != 2 && size != 4))
        return false;

    void *host = NULL;
    uint32_t hostSize = 0;
    bool isFloatField = false;

    if (fieldOff < 0x04u)
    {
        host = &entry.m_eFireType;
        hostSize = 4;
        fieldOff -= 0x00u;
    }
    else if (fieldOff < 0x08u)
    {
        host = &entry.m_fTargetRange;
        hostSize = 4;
        fieldOff -= 0x04u;
        isFloatField = true;
    }
    else if (fieldOff < 0x0Cu)
    {
        host = &entry.m_fWeaponRange;
        hostSize = 4;
        fieldOff -= 0x08u;
        isFloatField = true;
    }
    else if (fieldOff < 0x10u)
    {
        host = &entry.m_modelId;
        hostSize = 4;
        fieldOff -= 0x0Cu;
    }
    else if (fieldOff < 0x14u)
    {
        host = &entry.m_modelId2;
        hostSize = 4;
        fieldOff -= 0x10u;
    }
    else if (fieldOff < 0x18u)
    {
        host = &entry.m_nWeaponSlot;
        hostSize = 4;
        fieldOff -= 0x14u;
    }
    else if (fieldOff < 0x1Cu)
    {
        host = &entry.m_nFlags;
        hostSize = 4;
        fieldOff -= 0x18u;
    }
    else if (fieldOff < 0x20u)
    {
        host = &entry.m_animGroup;
        hostSize = 4;
        fieldOff -= 0x1Cu;
    }
    else if (fieldOff < 0x22u)
    {
        host = &entry.m_nAmmo;
        hostSize = 2;
        fieldOff -= 0x20u;
    }
    else if (fieldOff < 0x24u)
    {
        host = &entry.m_nDamage;
        hostSize = 2;
        fieldOff -= 0x22u;
    }
    else if (fieldOff < 0x28u)
    {
        host = &entry.m_vecFireOffset.x;
        hostSize = 4;
        fieldOff -= 0x24u;
        isFloatField = true;
    }
    else if (fieldOff < 0x2Cu)
    {
        host = &entry.m_vecFireOffset.y;
        hostSize = 4;
        fieldOff -= 0x28u;
        isFloatField = true;
    }
    else if (fieldOff < 0x30u)
    {
        host = &entry.m_vecFireOffset.z;
        hostSize = 4;
        fieldOff -= 0x2Cu;
        isFloatField = true;
    }
    else if (fieldOff < 0x34u)
    {
        host = &entry.m_SkillLevel;
        hostSize = 4;
        fieldOff -= 0x30u;
    }
    else if (fieldOff < 0x38u)
    {
        host = &entry.m_nReqStatLevel;
        hostSize = 4;
        fieldOff -= 0x34u;
    }
    else if (fieldOff < 0x3Cu)
    {
        host = &entry.m_fAccuracy;
        hostSize = 4;
        fieldOff -= 0x38u;
        isFloatField = true;
    }
    else if (fieldOff < 0x40u)
    {
        host = &entry.m_fMoveSpeed;
        hostSize = 4;
        fieldOff -= 0x3Cu;
        isFloatField = true;
    }
    else if (fieldOff < 0x44u)
    {
        host = &entry.m_animLoopStart;
        hostSize = 4;
        fieldOff -= 0x40u;
        isFloatField = true;
    }
    else if (fieldOff < 0x48u)
    {
        host = &entry.m_animLoopEnd;
        hostSize = 4;
        fieldOff -= 0x44u;
        isFloatField = true;
    }
    else if (fieldOff < 0x4Cu)
    {
        host = &entry.m_animFireTime;
        hostSize = 4;
        fieldOff -= 0x48u;
        isFloatField = true;
    }
    else if (fieldOff < 0x50u)
    {
        host = &entry.m_anim2LoopStart;
        hostSize = 4;
        fieldOff -= 0x4Cu;
        isFloatField = true;
    }
    else if (fieldOff < 0x54u)
    {
        host = &entry.m_anim2LoopEnd;
        hostSize = 4;
        fieldOff -= 0x50u;
        isFloatField = true;
    }
    else if (fieldOff < 0x58u)
    {
        host = &entry.m_anim2FireTime;
        hostSize = 4;
        fieldOff -= 0x54u;
        isFloatField = true;
    }
    else if (fieldOff < 0x5Cu)
    {
        host = &entry.m_animBreakoutTime;
        hostSize = 4;
        fieldOff -= 0x58u;
        isFloatField = true;
    }
    else if (fieldOff < 0x60u)
    {
        host = &entry.m_fSpeed;
        hostSize = 4;
        fieldOff -= 0x5Cu;
        isFloatField = true;
    }
    else if (fieldOff < 0x64u)
    {
        host = &entry.m_fRadius;
        hostSize = 4;
        fieldOff -= 0x60u;
        isFloatField = true;
    }
    else if (fieldOff < 0x68u)
    {
        host = &entry.m_fLifeSpan;
        hostSize = 4;
        fieldOff -= 0x64u;
        isFloatField = true;
    }
    else if (fieldOff < 0x6Cu)
    {
        host = &entry.m_fSpread;
        hostSize = 4;
        fieldOff -= 0x68u;
        isFloatField = true;
    }
    else if (fieldOff < 0x6Eu)
    {
        host = &entry.m_nAimOffsetIndex;
        hostSize = 2;
        fieldOff -= 0x6Cu;
    }
    else if (fieldOff == 0x6Eu)
    {
        host = &entry.m_defaultCombo;
        hostSize = 1;
        fieldOff = 0;
    }
    else if (fieldOff == 0x6Fu)
    {
        host = &entry.m_nCombosAvailable;
        hostSize = 1;
        fieldOff = 0;
    }
    else
    {
        return false;
    }

    if (write)
    {
        if (isFloatField && size == 4 && fieldOff == 0 && !IsFiniteFloat32(*value))
            return false;
        return WriteLe(host, hostSize, fieldOff, size, *value);
    }
    return ReadLe(host, hostSize, fieldOff, size, value);
}

}  // namespace pc_weapon_info
