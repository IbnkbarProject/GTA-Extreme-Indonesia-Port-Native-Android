// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Entity.h"
#include <stddef.h>
#include "../Core/dma.h"

// 0x38 bytes, the building pool's stride (CPool<CBuilding>::New): no members of its own
class CBuilding : public CEntity
{
public:
    CBuilding();
#if defined(PLATFORM_LINUX)
    // Phase 7H: throw(), as CDummy's: a full pool gives new NULL, not a constructor on NULL
    static void *operator new(size_t nSize) throw();
#else
    static void *operator new(size_t nSize);
#endif
    static void operator delete(void *pVoid);
    void ReplaceWithNewModel(int32 index);
};

class CAnimatedBuilding : public CBuilding
{
public:
    CAnimatedBuilding() {}
    virtual void ProcessControl() {}  // vtable 10
    virtual void ProcessCollision() { SetIsInSafePosition(true); }  // vtable 11
    virtual void PreRender();  // vtable 17
};

// Building.cpp's: whether a building pointer points at a live building in its pool
bool IsBuildingPointerValid(CBuilding *pBuilding);
