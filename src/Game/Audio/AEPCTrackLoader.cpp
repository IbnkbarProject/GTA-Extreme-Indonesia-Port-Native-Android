// PC's stream track loader file, named after libGTASA's PC-only, code-less AEPCTrackLoader.cpp. Its code (4e0930-4e0e80)
// and .rdata (85f178-85f1cc) come right after AEPCBankLoader.cpp's, where that unit sorts among the folder's objects
// (#3751, docs/symptoms/2026-11-22-0700-*). The class keeps this tree's name, as PC's isn't known: Android's build has
// CAEMP3TrackLoader in its place.
#include "AETrackLoader.h"
#include "../Core/FileMgr.h"
#include "../RwStuff/MemoryMgr.h"
#include "AEDataStream.h"
// not in Android's, but the original's file works out Camera.h's and handlingMgr.h's constants at startup (84c600-84c6a0,
// #383): their 0.005, 3.6 and 50 at 85f178 come right before this file's strings, after AEPCBankLoader.cpp's
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

// getDvdGamePath
#include "../win/osw.h"

CAETrackLoader::CAETrackLoader()
    : m_bInitialised(false),
      m_pDvdGamePath(NULL)
{
}

CAETrackLoader::~CAETrackLoader()
{
    if (m_bInitialised)
    {
        CMemoryMgr::Free(m_pTrackLookupTable);
        CMemoryMgr::Free(m_pStreamPackTable);
    }

    if (m_pDvdGamePath)
        delete[] m_pDvdGamePath;
}

// Android's order from here (its AEMP3TrackLoader.cpp: Initialise, LoadStreamPackTable, LoadTrackLookupTable,
// GetDataStream), then PC's own two. cl emits them in the original's order (4e0930-4e0d20), as Initialise and
// GetDataStream wait to the end: GetDataStream's `delete stream`, the unit's first, holds it for
// CAEDataStream's scalar deleting destructor, and ReadTrackHeader's then doesn't (#3751). In address order,
// ReadTrackHeader was the one held, and the object asked for lstrcatA before lstrcpyA (the IAT's last 2 slots)
bool CAETrackLoader::Initialise()
{
    if (!LoadStreamPackTable())
        return false;

    if (!LoadTrackLookupTable())
        return false;

    m_bStreamsOnDvd = false;

    char *fileName = new char[lstrlenA(m_pStreamPackTable->BaseFilename) + 47];

    lstrcpyA(fileName, "AUDIO\\STREAMS\\");
    lstrcatA(fileName, m_pStreamPackTable->BaseFilename);

    s_native hFile = CFileMgr::OpenFile(fileName, "r");

    bool bFound = false;

    if (hFile > 0)
    {
        m_bStreamsOnDvd = false;
        CFileMgr::CloseFile(hFile);
        bFound = true;
    }
    else
    {
        m_pDvdGamePath = getDvdGamePath();

        if (m_pDvdGamePath)
        {
            lstrcpyA(fileName, m_pDvdGamePath);
            lstrcatA(fileName, "AUDIO\\STREAMS\\");
            lstrcatA(fileName, m_pStreamPackTable->BaseFilename);

            hFile = CFileMgr::OpenFile(fileName, "r");

            if (hFile > 0)
            {
                m_bStreamsOnDvd = true;
                CFileMgr::CloseFile(hFile);
                bFound = true;
            }
        }
    }

    if (bFound)
    {
        delete[] fileName;

        m_bInitialised = true;

        return true;
    }

    delete[] fileName;

    return false;
}

bool CAETrackLoader::LoadStreamPackTable()
{
    DWORD dwSize;
    HANDLE file = CreateFileA("AUDIO\\CONFIG\\STRMPAKS.DAT", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);

    if (file == INVALID_HANDLE_VALUE)
        return false;

    dwSize = GetFileSize(file, NULL);

    m_pStreamPackTable = (tStreamPackFile *)CMemoryMgr::Malloc(dwSize, 0);

    ReadFile(file, m_pStreamPackTable, dwSize, &dwSize, NULL);

    CloseHandle(file);

    m_numPacks = dwSize / sizeof(tStreamPackFile);

    return true;
}

bool CAETrackLoader::LoadTrackLookupTable()
{
    DWORD dwRead;
    HANDLE file = CreateFileA("AUDIO\\CONFIG\\TRAKLKUP.DAT", GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);

    if (file == INVALID_HANDLE_VALUE)
        return false;

    DWORD dwSize = GetFileSize(file, NULL);

    m_pTrackLookupTable = (tTrackLookup *)CMemoryMgr::Malloc(dwSize, 0);

    ReadFile(file, m_pTrackLookupTable, dwSize, &dwRead, NULL);

    m_numTracks = dwSize / sizeof(tTrackLookup);

    CloseHandle(file);

    return true;
}

CAEDataStream *CAETrackLoader::GetDataStream(unsigned int TrackID)
{
    char *fileName;

    if (TrackID >= m_numTracks)
        return NULL;

    if (m_pTrackLookupTable[TrackID].PackFile > m_numPacks)
        return NULL;

    unsigned int size;

    if (m_bStreamsOnDvd)
        size = lstrlenA(m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename) +
               lstrlenA(m_pDvdGamePath) + 21;
    else
        size = lstrlenA(m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename) + 21;
#if defined(PLATFORM_LINUX)
    if (!m_bStreamsOnDvd)
        size += lstrlenA(CFileMgr::PortRootDirectory());
#endif

    fileName = new char[size];

    if (m_bStreamsOnDvd)
    {
        lstrcpyA(fileName, m_pDvdGamePath);
        lstrcatA(fileName, "AUDIO\\STREAMS\\");
    }
    else
#if defined(PLATFORM_LINUX)
    {
        lstrcpyA(fileName, CFileMgr::PortRootDirectory());
        lstrcatA(fileName, "AUDIO\\STREAMS\\");
    }
#else
        lstrcpyA(fileName, "AUDIO\\STREAMS\\");
#endif

    lstrcatA(fileName, m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename);

    CAEDataStream *stream =
        new CAEDataStream(TrackID, fileName, m_pTrackLookupTable[TrackID].FileOffset + sizeof(tTrackHeader),
                          m_pTrackLookupTable[TrackID].NumBytes, true);

#if !defined(PLATFORM_LINUX)
    // the ports' stream thread opens the full path above instead: the working directory is the whole process's, and
    // this moved it under the main thread's feet (a mission pack's files "missing" at New Game)
    CFileMgr::SetDir("");
#endif

    if (!stream->Initialise())
    {
        if (stream)
            delete stream;

        stream = NULL;
    }

    return stream;
}

tTrackHeader *CAETrackLoader::ReadTrackHeader(unsigned int TrackID)
{
    char *fileName;

#if defined(PLATFORM_LINUX)
    if (!m_pTrackLookupTable || !m_pStreamPackTable || TrackID >= m_numTracks)
        return NULL;

    if (m_pTrackLookupTable[TrackID].PackFile >= m_numPacks)
        return NULL;
#else
    if (TrackID > m_numTracks)
        return NULL;

    if (m_pTrackLookupTable[TrackID].PackFile > m_numPacks)
        return NULL;
#endif

    int size;

    if (m_bStreamsOnDvd)
        size = lstrlenA(m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename) +
               lstrlenA(m_pDvdGamePath) + 21;
    else
        size = lstrlenA(m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename) + 21;

    fileName = new char[size];

    if (m_bStreamsOnDvd)
    {
        lstrcpyA(fileName, m_pDvdGamePath);
        lstrcatA(fileName, "AUDIO\\STREAMS\\");
    }
    else
        lstrcpyA(fileName, "AUDIO\\STREAMS\\");

    lstrcatA(fileName, m_pStreamPackTable[m_pTrackLookupTable[TrackID].PackFile].BaseFilename);

    tTrackHeader *header = new tTrackHeader;

    CAEDataStream *stream = new CAEDataStream(TrackID, fileName, m_pTrackLookupTable[TrackID].FileOffset,
                                              m_pTrackLookupTable[TrackID].NumBytes, true);

    stream->Initialise();
    stream->FillBuffer(header, sizeof(tTrackHeader));

    if (stream)
        delete stream;

    return header;
}

bool CAETrackLoader::isCurrentAudioStreamAvailable()
{
    char fileName[MAX_PATH];

    m_pDvdGamePath = getDvdGamePath();

    if (m_pDvdGamePath)
    {
        lstrcpyA(fileName, m_pDvdGamePath);
        lstrcatA(fileName, "AUDIO\\STREAMS\\");
        lstrcatA(fileName, m_pStreamPackTable->BaseFilename);

        s_native hFile = CFileMgr::OpenFile(fileName, "r");

        if (hFile > 0)
        {
            m_bStreamsOnDvd = true;
            CFileMgr::CloseFile(hFile);
        }
        else
            m_bStreamsOnDvd = false;
    }
    else
        m_bStreamsOnDvd = false;

    return m_bStreamsOnDvd;
}
