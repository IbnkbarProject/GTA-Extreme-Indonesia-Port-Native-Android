// Partial: declarations are added as decompiled units need them.
#pragma once

#include "dma.h"

// windows.h defines this as a macro, and a file can include it before this header
#ifdef GetCurrentDirectory
#undef GetCurrentDirectory
#endif

class CFileMgr
{
public:
    static void Initialise();
    static void ChangeDir(const char *pDirName);
    static void SetDir(const char *pDirName);
    static void SetDirMyDocuments();
    // Android's ids are u_native; here they're s_native, ints as the labels have them (the port's are pointer-wide: a
    // FILE *, #4421)
    static int32 LoadFile(const char *pFilename, uint8 *pBuffer, int32 bufferSize, const char *pReadString);
    static s_native OpenFile(const char *pFilename, const char *pReadString);
    static s_native OpenFileForWriting(const char *pFilename);
    static s_native OpenFileForAppending(const char *pFilename);
    // Android's ReadBytes, which the label here calls Read
    static int32 Read(s_native id, char *pData, int32 size);
    static int32 Write(s_native id, char *pData, int32 size);
    static bool Seek(s_native id, int32 offset, int32 origin);
    static bool ReadLine(s_native id, char *pLine, int32 maxLen);
    static int32 CloseFile(s_native id);
    static int32 GetTotalSize(s_native id);
    static int32 Tell(s_native id);
    static void InitCdSystem();
    static void InitCd();
    static int GetErrorReadWrite(s_native FileHandle);
    static int32 GetCdError();
    static const char *GetCdErrorString(int32 err);
    static bool GetCdFile(const char *pFilename, uint32 &posn, uint32 &size);
    static int32 ReadCd(uint32 sector, char *pData, uint32 size);
    static bool SyncCd();

    static int32 IsDVDDualLayer() { return ms_dualLayer; }
    // declared without a body in Android; streaming.cpp's copy (407050) follows IsDVDDualLayer's
    static uint32 GetDVDLayer1Start() { return ms_layerStart; }
    // declared without a body in Android; AEUserRadioTrackManager.cpp has the copy (4f2f70)
    static char *GetCurrentDirectory() { return ms_dirName; }
#if defined(PLATFORM_LINUX)
    // the game's folder, ending in a backslash: for opens that must not move the working directory
    static const char *PortRootDirectory() { return ms_rootDirName; }
#endif
private:
    static int32 ms_dualLayer;
    static uint32 ms_layerStart;

private:
    static char ms_rootDirName[128];
    static char ms_dirName[128];
};
