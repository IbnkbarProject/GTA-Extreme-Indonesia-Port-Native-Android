// Partial: declarations are added as decompiled units need them.
#pragma once

#include <string.h>
#include "../../../OSWrapper/arch64define.h"
#include "../../../OSWrapper/OS_BASE/OS/OSMutex.h"
#include "RQEnums.h"

// PC: defined in glue/rwmbr_os.cpp: the queue's thread sleeps until hasWork(), and the main thread wakes it (#4654)
void PortRenderQueueSleep(bool (*hasWork)());
void PortRenderQueueWake();

// The queue's alignment, a pointer's size: the arm64 original rounds its data to 8 bytes, in 64-bit arithmetic
// (`size_t`'s), armv7's to 4. The original's spelling is unconfirmed (no macros in the DWARF)
#define RQ_ALIGN_MASK (sizeof(u_native) - 1)

enum RQCommand
{
    rqVertexBufferSelect,
    rqVertexBufferCreate,
    rqVertexBufferUpdate,
    rqVertexBufferCPU,
    rqVertexBufferDelete,
    rqIndexBufferSelect,
    rqIndexBufferCreate,
    rqIndexBufferUpdate,
    rqIndexBufferCPU,
    rqIndexBufferDelete,
    rqVertexStateCreate,
    rqVertexStateApply,
    rqVertexStateDelete,
    rqSetVertexDescription,
    rqDrawIndexed,
    rqDrawNonIndexed,
    rqBuildShader,
    rqSelectShader,
    rqDeleteShader,
    rqInitTexture,
    rqTextureMipMode,
    rqTextureWrap,
    rqTextureMip,
    rqTextureAniso,
    rqSelectTexture,
    rqDeleteTexture,
    rqTargetCreate,
    rqTargetSelect,
    rqTargetDelete,
    rqTargetViewport,
    rqTargetClear,
    rqTargetScissor,
    rqEnableDepthRead,
    rqEnableDepthWrite,
    rqEnableBlend,
    rqBlendFunc,
    rqDepthFunc,
    // PC: the stencil test, which PC's stencil shadows set (D3D9's D3DRS_STENCIL*, through RenderWare's stencil
    // render states: driver/mbr/barstate.cpp). Android's game draws no stencil, so its queue has no such commands
    rqEnableStencil,
    rqStencilFunc,
    rqStencilOp,
    rqStencilWriteMask,
    rqSetCull,
    rqDisableCull,
    rqSetAlphaTest,
    rqSetZBias,
    rqSetWindingOrder,
    rqFree,
    rqCopy,
    rqInit,
    rqReadPixels,
    rqSwapBuffers,
    rqDebugMarker,
    rqShutdown,
    rqCleanup,
    rqTextureFromBackBuffer,  // PC: the camera's copy into a texture on the GPU (basprigl.cpp)
#if defined(__ANDROID__)
    rqWorldBegin, rqHudBegin,
#endif
    RQC_MAX,
};

typedef void (*RQCommandFunction)(char *&);

// v1.0.4 (v54): set by the queue's thread when it failed (render_lifecycle.h's FAILED), before it wakes any waiter
extern int rqFailed;

struct RenderQueue
{
    // PC: RQC_MAX of each (was 50, Android's command count, which the stencil commands outgrow)
    RQCommandFunction commands[RQC_MAX];
    int commandSizes[RQC_MAX];
    const char *commandNames[RQC_MAX];
    bool multiThread;
    bool useMutex;
    OSMutex commandMutex;
    char *queueStart;
    char *queueEnd;
    char *renderPointer;
    bool flushQueue;
    bool finishQueue;
    char *mainPointer;
    char *mainWorkPointer;
    RQCommand curQueueingCommand;
    RenderQueue();
    ~RenderQueue();
    char *ProcessCommand(char *curPointer);
    bool Process();
    int ProcessEx();
    void Reset();
    // v1.0.4 (v54): RQ_DONE, or RQ_FAILED (render_lifecycle.h) when the queue's thread could not get its context and
    // surface back: the queued commands were dropped, not run, and nothing more is drawn
    int Flush();
    int Finish();
    // v1.0.4 (v54): after RQ_FAILED, on the main thread (the queue's thread no longer reads the queue): drop what is
    // queued
    void DiscardFailed();
    // Phase 7I: single producer, single consumer. Only this (main) thread moves mainPointer and only the queue's thread
    // moves renderPointer while both run (Reset runs on the queue's thread while the main thread waits in Flush; Grow
    // after a Flush), so the commands are published by one store, not a lock and an atomic add per command (thousands a
    // frame). The store is seq_cst: with PortRenderQueueWake's seq_cst load of the sleep flag, and the queue's thread
    // setting that flag before its last seq_cst look at mainPointer, a command queued as it goes to sleep is either
    // seen by that look or signals it (no lost wake-up)
    void ApplyQueued()
    {
        __atomic_store_n(&mainPointer, mainWorkPointer, __ATOMIC_SEQ_CST);

        if (!multiThread)
        {
            // v1.0.4 (v54): a failed queue's context is gone: the shutdown's commands are dropped, not run on it
            if (__atomic_load_n(&rqFailed, __ATOMIC_ACQUIRE))
                DiscardFailed();
            else
                Process();
        }
        else
            PortRenderQueueWake();  // PC: Android's thread polls (#4654)

        if (mainPointer + 1024 > queueEnd)
            Flush();
    }
    void QueueCommand(RQCommand cmd)
    {
        curQueueingCommand = cmd;
        *(RQCommand *)mainWorkPointer = cmd;
        mainWorkPointer += sizeof(RQCommand);
    }
    void QueueDataAligned(const void *data, unsigned int bytes)
    {
        mainWorkPointer = (char *)(((u_native)mainWorkPointer + RQ_ALIGN_MASK) & ~RQ_ALIGN_MASK);
        memcpy(mainWorkPointer, data, bytes);
        // an if/else: the original's arm64 select tests (bytes & mask) == 0, and the merged add has line 0
        if (bytes & RQ_ALIGN_MASK)
            mainWorkPointer += (bytes + RQ_ALIGN_MASK) & ~RQ_ALIGN_MASK;
        else
            mainWorkPointer += bytes;
    }
    void QueueAlign() { mainWorkPointer = (char *)(((u_native)mainWorkPointer + RQ_ALIGN_MASK) & ~RQ_ALIGN_MASK); }
    // keeps the queue word-aligned: QueueImmCPUData queues byte sizes that aren't multiples of 4 back to back
    void QueueData(const void *data, unsigned int bytes)
    {
        memcpy(mainWorkPointer, data, bytes);
        mainWorkPointer += (bytes + sizeof(unsigned int) - 1) & ~(sizeof(unsigned int) - 1);
    }
    // PC: a command bigger than the whole queue (the high-poly models of a total conversion) can't be made room for by
    // a flush, which wrote it past the queue's end: the queue grows instead
    void PrepareFor(unsigned int size)
    {
        if ((size_t)size + 1024 + RQ_ALIGN_MASK > (size_t)(queueEnd - queueStart))
            Grow(size);
        else if (!HasFree(size))
            Flush();
    }
    // flushes, then replaces the queue's memory with a block that takes `size` bytes
    void Grow(unsigned int size);
    // v1.0.2 (v49): flushes, then puts a grown queue back to its first size (memory pressure, between frames): the
    // bytes given back, 0 when it was not grown or a command is half queued
    unsigned int Shrink();
    bool HasFree(unsigned int size) { return mainPointer + size + RQ_ALIGN_MASK <= queueEnd; }
    static void Initialize();
    static void Kill();
};

// defined in RenderQueue.cpp
extern RenderQueue *renderQueue;

// defined in RenderQueue.cpp
void RQ_CheckThread();

template <typename T>
inline T RQMax(T a, T b)
{
    return a > b ? a : b;
}

// defined in RenderQueue.cpp (PC: was es2/RQES2Misc.cpp)
extern "C" bool RQCaps[RQC_MAXCAP];

inline bool RQIsPowerOf2(unsigned int val)
{
    return (val & (val - 1)) == 0;
}

inline bool RQHasCap(RQCapability cap)
{
    return RQCaps[cap];
}

template <typename T>
inline T RQ_PopFromQueue(char *&data)
{
    T ret;
    memcpy(&ret, data, sizeof(T));
    data += sizeof(T);
    return ret;
}

template <typename T>
inline T RQ_PopFromQueueAligned(char *&data)
{
    data = (char *)(((u_native)data + RQ_ALIGN_MASK) & ~RQ_ALIGN_MASK);
    T ret;
    memcpy(&ret, data, sizeof(T));
    data += sizeof(T);
    return ret;
}

template <typename T>
inline T RQMin(T a, T b)
{
    return a < b ? a : b;
}

template <typename T>
inline const T *RQ_GetFromQueue(char *&data)
{
    const T *ret = (const T *)data;
    data += sizeof(T);
    return ret;
}

inline const char *RQ_GetDataQueue(char *&data, unsigned int size)
{
    const char *ret = (const char *)(((u_native)data + RQ_ALIGN_MASK) & ~RQ_ALIGN_MASK);
    if (size & RQ_ALIGN_MASK)
        size = (size + RQ_ALIGN_MASK) & ~RQ_ALIGN_MASK;
    data = (char *)ret + size;
    return ret;
}
