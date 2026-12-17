// Phase 7G: the streamer's near-camera tier (streaming.cpp's GetNextFileOnCd).
//
// PC's GetNextFileOnCd reads the requested files in gta3.img's sector order from where the drive is (cdPosn), then
// wraps to the first. With TINGGI's 100% draw distance the renderer queued some 600 distant buildings, and Jefferson's
// own TXDs (jeffers4_lae.txd at sector 566,998, laeroads2s.txd at 570,882) sit near the end of the image: CJ's street
// waited behind the whole city on its LODs. Models AddModelsToRequestList asks for (the 80 m around the player) that
// have a LOD are marked near, and so are the TXDs they wait for; when there is no priority request, the next near file
// in the same sector order goes first. STRFLAG_PRIORITY_LOAD stays the first tier: nothing here touches it.
// Standard C++ only: host-tested.
#pragma once

#include <stdint.h>

#define PORT_NEAR_REQUEST_RADIUS 80.0f

struct PortCdPick
{
    uint32_t nextPosn, firstPosn;
    int32_t next, first;

    void Reset()
    {
        nextPosn = firstPosn = 0xFFFFFFFFu;
        next = first = -1;
    }

    // a requested file at posn on the image, with the drive at cdPosn: PC's two candidates
    void Offer(int32_t index, uint32_t posn, uint32_t cdPosn)
    {
        if (posn < firstPosn) {
            firstPosn = posn;
            first = index;
        }
        if (posn < nextPosn && posn >= cdPosn) {
            nextPosn = posn;
            next = index;
        }
    }

    // the next file past the drive, else the first: -1 for none
    int32_t Result() const { return next != -1 ? next : first; }
};

// the near tier applies only while no priority request is waiting (or when the caller reads without priority)
inline bool PortNearTierActive(bool usePriority, int32_t numPriorityRequests)
{
    return !usePriority || numPriorityRequests == 0;
}

// an entity counts as near when it has a LOD (an HD building or dummy) and lies within the radius of the centre
inline bool PortIsNearRequest(bool hasLod, float dx, float dy)
{
    return hasLod && dx * dx + dy * dy <= PORT_NEAR_REQUEST_RADIUS * PORT_NEAR_REQUEST_RADIUS;
}

// Phase 7G: IplStore.cpp's LoadScene padding. An exterior stream IPL whose box (left..right x bottom..top, CRect's
// order) comes within pad of (x, y) is loaded with the scene: lae_stream3.ipl starts 8 m north of Jefferson's spawn
#define PORT_IPL_LOADSCENE_PAD 90.0f

// Phase 7H: the padding every frame as well, with a margin so an IPL at the edge is not loaded and dropped in turn:
// one not loaded yet is taken within PORT_IPL_STREAM_PAD (the [lod-watch] report's radius), a loaded one (and every
// one during a LoadScene) is kept to PORT_IPL_LOADSCENE_PAD
#define PORT_IPL_STREAM_PAD 60.0f

inline float PortIplPadRadius(bool loadScene, bool loaded)
{
    return loadScene || loaded ? PORT_IPL_LOADSCENE_PAD : PORT_IPL_STREAM_PAD;
}

inline bool PortRectWithin(float left, float bottom, float right, float top, float x, float y, float pad)
{
    float dx = x < left ? left - x : x > right ? x - right : 0.0f;
    float dy = y < bottom ? bottom - y : y > top ? y - top : 0.0f;
    return dx * dx + dy * dy <= pad * pad;
}
