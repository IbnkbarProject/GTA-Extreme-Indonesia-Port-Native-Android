// The CD image streaming layer's interface (eecdstream_osw.cpp). Android declares these where it calls them; this is
// their home, with PC's signatures (eecdstream_osw.cpp's matched definitions).
#pragma once

#include "../../Core/dma.h"

// names ours, not the original's (unconfirmed)
#if defined(PLATFORM_LINUX)
// v1.0.0 (v42): the streaming images share this table with the audio's nine SFX paks (CAEBankLoader opens them after
// InitImageList and before gta.dat's IMG lines), so 32 left gta.dat 15 images where CStreaming has room for 29. An
// image's index is a position's top 8 bits, and 64 << 24 still fits an int32
#define MAX_CDIMAGES 64  // image files open at once
#else
#define MAX_CDIMAGES 32  // image files open at once
#endif
#define CDSTREAM_SECTOR_SIZE 2048  // the unit of a stream position and size
// a stream position holds the image in its top 8 bits and the sector in the rest
#define CDSTREAM_IMAGE_SHIFT 24
#define CDSTREAM_SECTOR_MASK 0xffffff
// CdStreamGetStatus's codes, besides 0 (idle). Real names unknown: named from their use in CdStreamGetStatus, as
// Android's streaming.cpp names them (was 255, 250 and 254)
#define CDSTREAM_STATUS_READING 255
#define CDSTREAM_STATUS_QUEUED 250
#define CDSTREAM_STATUS_READ_ERROR 254

extern char gCdImageNames[MAX_CDIMAGES][64];

// PC only: the first image's size
int32 GetGTA3ImgSize();
void CdStreamInit(int numChannels);
void CdStreamShutdown();
int CdStreamOpen(const char *pFilename, bool bUseHardDrive);
int CdStreamRead(int cid, void *pBuffer, unsigned int posn, unsigned int size);
int CdStreamGetStatus(int cid);
int CdStreamGetLastPosn();
int CdStreamSync(int cid);
void CdStreamRemoveImages();
#if defined(PLATFORM_LINUX)
// v1.0.4 (v54): CdStreamGetStatus's answer without taking a read error from the channel (CdStreamGetStatus hands an
// error out once and clears it). For the catch-up's "has this read ended" look: ProcessLoadingChannel still gets the
// error from CdStreamGetStatus (cdstream_linux.cpp)
int CdStreamPeekStatus(int cid);
#endif
