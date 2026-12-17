// Partial: declarations are added as decompiled units need them.
#pragma once

#include <stddef.h>
#include "Entity.h"

class CDummy : public CEntity
{
public:
    CDummy();
    virtual ~CDummy();  // vtable 0
#if defined(PLATFORM_LINUX)
    // Phase 7H: throw(), so a full pool's NULL is returned by new instead of being constructed (CPlaceable's
    // constructor on NULL, the tester's crash in CFileLoader::LoadObjectInstance)
    static void *operator new(size_t nSize) throw();
#else
    static void *operator new(size_t nSize);
#endif
    static void operator delete(void *pVoid);
};

// defined in Dummy.cpp; which header declares them isn't in the DWARF (this one, unconfirmed)
bool IsDummyPointerValid(CDummy *pDummy);
bool IsDummyPointerValid_NotInWorld(CDummy *pDummy);
