#include "fxMem.h"
#include "../RwStuff/MemoryMgr.h"

#include <string.h>
#if defined(PLATFORM_LINUX)
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#endif

#if defined(PLATFORM_LINUX)
// v1.0.2 (v49): the pool is an anonymous mapping (Init), which Exit unmaps; false when it fell back to the heap
static bool s_fxPoolMapped;

#endif
FxMemoryPool_c::FxMemoryPool_c()
{
}

FxMemoryPool_c::~FxMemoryPool_c()
{
}

bool8 FxMemoryPool_c::Init()
{
    // This build's pool is 1 MB, where Android's is 512 KB.
#if defined(PLATFORM_LINUX)
    // v1.0.1: 16 MB, room for a mod's EffectLoader effects (DBALL Z's 140) after effects.fxp
    m_size = 16 * 1024 * 1024;
#else
    m_size = FX_MEM_POOL_SIZE;
#endif
    m_currByte = 0;

#if defined(PLATFORM_LINUX)
    // v1.0.2 (v49): the memset below made all 16 MB resident for the game's life, effects mod or not, which a 3.7 GB
    // Android Go phone (lmkd's kills in port_tecno_kl4_v48_latest_10.log) can't spare. An anonymous mapping is zeroed
    // by the kernel and takes RAM only for the pages the effects touch; the 16 MB of room (EffectLoader, DBALL Z) stay
    {
        void *pMapped = mmap(NULL, m_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (pMapped != MAP_FAILED)
        {
            m_pMem = (uint8 *)pMapped;
            s_fxPoolMapped = true;
            return true;
        }
        s_fxPoolMapped = false;
    }
#endif
    m_pMem = (uint8 *)CMemoryMgr::Malloc(m_size, 0);

    if (m_pMem == NULL)
        return false;

    memset(m_pMem, 0, m_size);

    return true;
}

void FxMemoryPool_c::Exit()
{
#if defined(PLATFORM_LINUX)
    if (m_pMem && s_fxPoolMapped)
    {
        munmap(m_pMem, m_size);
        m_pMem = NULL;
        s_fxPoolMapped = false;
        return;
    }
#endif
    if (m_pMem)
        CMemoryMgr::Free(m_pMem);
}

void FxMemoryPool_c::Reset()
{
    m_currByte = 0;
}

uint8 *FxMemoryPool_c::GetMem(s_native numBytes, int32 alignment)
{
#if defined(PLATFORM_LINUX)
    // v1.0.1: the original hands out memory past the pool's end once it's full (an effects.fxp, or a mod's effects,
    // bigger than it). Its callers write to what they get at once and never test it, so a full pool gives zeroed
    // memory of its own (kept for the game's life, as the pool is) and says so, in place of a NULL they'd crash on
    uint32 aligned = m_currByte;
    if (alignment > 0 && aligned % (uint32)alignment)
        aligned += (uint32)alignment - aligned % (uint32)alignment;
    if (!m_pMem || numBytes < 0 || aligned > m_size || (uint32)numBytes > m_size - aligned)
    {
        static int said;
        if (said < 4)
        {
            said++;
            fprintf(stderr, "[fx] FxMemoryPool_c::GetMem: the %u-byte pool is full (%u used, %u more wanted)\n",
                    (unsigned)m_size, (unsigned)m_currByte, (unsigned)numBytes);
        }
        return (uint8 *)calloc(1, numBytes > 0 ? (size_t)numBytes : 1);
    }
    m_currByte = aligned;
    uint8 *pMem = &m_pMem[m_currByte];
    m_currByte += (uint32)numBytes;

    return pMem;
#else
    int32 rem = m_currByte % alignment;
    if (rem > 0)
        m_currByte += alignment - rem;

    uint8 *pMem = &m_pMem[m_currByte];
    m_currByte += (uint32)numBytes;

    return pMem;
#endif
}

// Android's is empty. This build shrinks the pool to what's been used.
void FxMemoryPool_c::Optimise()
{
#if defined(GTA_PORT) || defined(GTA_FIXES)
    // The ports leave the pool as it is, as Android's empty Optimise does (#4660): the blueprints loaded into it point
    // into it, and PC's heap shrinks a block in place where a C library's realloc may move it (glibc under qemu-user
    // does, as macOS's malloc can when the size drops to a smaller size class), which left every pointer dangling.
    // Fix from SilentPatch (MIT, by Silent): its "heap corruption fix" removes LoadFxProject's call to this (5c25d3),
    // the only one. Nothing in the language keeps a shrinking realloc in place, and if the block moves, every
    // blueprint, key table and emitter particle the effects project loaded into the pool is freed memory the game
    // goes on using; so GTA_FIXES keeps the whole pool too, at the cost of the unused part of its 1 MB
#else
    m_pMem = (uint8 *)CMemoryMgr::Realloc(m_pMem, m_currByte, 0);
    m_size = m_currByte;
#endif
}
