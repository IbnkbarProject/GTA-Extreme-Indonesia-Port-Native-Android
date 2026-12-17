// imfx.asi's CLensflare, CMoonphases, CWaterDrops and CProportionalCoronas (its CBloodSpots is an empty function the
// mod never patches in, so there is nothing of it to port). Differences from the mod on PC:
//  - its pixel sizes are scaled from a 768 pixel high screen
//  - the moon's source blend DESTALPHA is ONE, which it is on PC's alpha-less back buffer
//  - blank and short lines of lensflare.dat are skipped, where the mod repeats the line before
#include "imfx_port.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <string>
#include <vector>

#include <rtpng.h>

#include "gtaind_formats.h"
#include "gtaind_mods.h"

#include "Core/Camera.h"
#include "Core/Clock.h"
#include "Core/Game.h"
#include "Core/Timer.h"
#include "Core/World.h"
#include "Core/player.h"
#include "Peds/PlayerPed.h"
#include "Renderer/Coronas.h"
#include "Renderer/weather.h"
#include "Renderer/zonecull.h"
#include "RwStuff/setup.h"
#include "Vehicles/Boat.h"
#include "Vehicles/Vehicle.h"
#include "skeleton/skeleton.h"
#include "Collision/ColPoint.h"

namespace {

enum { MAX_WATER_DROPS = 8, WATER_DROP_TIME = 3000, WATER_DROP_FADE_TIME = 1000 };

struct WaterDrop {
    bool active;
    unsigned int time;
    float x, y, size;
};

std::vector<gtaind::FlareSprite> flare;
std::vector<RwTexture *> flareTextures;  // one per sprite; sprites of one file share it
std::map<std::string, RwTexture *> loaded;
gtaind::MoonConfig moon;
RwTexture *moonTexture;
RwTexture *dropTexture;
WaterDrop drops[MAX_WATER_DROPS];

float PixelScale() { return RsGlobal.screenHeight / 768.0f; }

std::string ModPath(const std::string &path)
{
    const char *data = getenv("GTASA_DATA");
    return std::string(data && *data ? data : ".") + "/" + path;
}

bool ReadText(const std::string &path, std::string *all)
{
    FILE *file = fopen(ModPath(path).c_str(), "rb");
    if (!file)
        return false;
    char buffer[4096];
    size_t read;
    while (all->size() < 65536 && (read = fread(buffer, 1, sizeof(buffer), file)) > 0)
        all->append(buffer, read);
    fclose(file);
    return true;
}

// The texture of a PNG under GTASA_DATA, loaded once; NULL (and one log line) if it can't be
RwTexture *LoadTexture(const std::string &path)
{
    std::map<std::string, RwTexture *>::iterator found = loaded.find(path);
    if (found != loaded.end())
        return found->second;

    RwTexture *texture = NULL;
    std::string full = ModPath(path);
    RwImage *image = RtPNGImageRead(full.c_str());
    if (image) {
        RwInt32 width, height, depth, flags;
        if (RwImageFindRasterFormat(image, rwRASTERTYPETEXTURE, &width, &height, &depth, &flags)) {
            RwRaster *raster = RwRasterCreate(width, height, depth, flags);
            if (raster) {
                if (RwRasterSetFromImage(raster, image))
                    texture = RwTextureCreate(raster);
                if (!texture)
                    RwRasterDestroy(raster);
            }
        }
        RwImageDestroy(image);
    }
    if (texture) {
        RwTextureSetFilterMode(texture, rwFILTERLINEAR);
        RwTextureSetAddressing(texture, rwTEXTUREADDRESSCLAMP);
    } else {
        fprintf(stderr, "[imfx] can't load %s\n", full.c_str());
    }
    loaded[path] = texture;
    return texture;
}

void LoadLensflare()
{
    std::string all;
    if (!ReadText("imfx/lensflare.dat", &all)) {
        fprintf(stderr, "[imfx] no imfx/lensflare.dat, the game's lens flares stay\n");
        return;
    }
    std::vector<gtaind::FlareSprite> sprites = gtaind::ParseLensflare(all);
    for (size_t i = 0; i < sprites.size(); i++) {
        RwTexture *texture = LoadTexture(sprites[i].path);
        if (texture) {
            flare.push_back(sprites[i]);
            flareTextures.push_back(texture);
        }
    }
    fprintf(stderr, "[imfx] lens flare: %d of %d sprites\n", (int)flare.size(), (int)sprites.size());
}

void LoadMoon()
{
    std::string all;
    if (!ReadText("imfx/moonphases.dat", &all) || !gtaind::ParseMoonphases(all, &moon)) {
        fprintf(stderr, "[imfx] no usable imfx/moonphases.dat, the game's moon stays\n");
        return;
    }
    if (moon.srcBlend == rwBLENDDESTALPHA)
        moon.srcBlend = rwBLENDONE;
    moonTexture = LoadTexture(moon.path);
}

// Four corners of a screen quad centred on (x, y), turned by `angle`, drawn with the given frame of its texture
void DrawQuad(float x, float y, float width, float height, float angle, float z, int r, int g, int b, int a, float u,
              float v, float uSize, float vSize)
{
    static const float corner[4][2] = {{-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f}};
    RwIm2DVertex vertices[4];
    float recipZ = 1.0f / RwCameraGetNearClipPlane(Scene.camera);
    float c = cosf(angle), s = sinf(angle);

    for (int i = 0; i < 4; i++) {
        float dx = corner[i][0] * width, dy = corner[i][1] * height;
        RwIm2DVertexSetScreenX(&vertices[i], x + dx * c + dy * s);
        RwIm2DVertexSetScreenY(&vertices[i], y - dx * s + dy * c);
        RwIm2DVertexSetScreenZ(&vertices[i], z);
        RwIm2DVertexSetCameraZ(&vertices[i], RwCameraGetNearClipPlane(Scene.camera));
        RwIm2DVertexSetRecipCameraZ(&vertices[i], recipZ);
        RwIm2DVertexSetIntRGBA(&vertices[i], r, g, b, a);
        RwIm2DVertexSetU(&vertices[i], u + (corner[i][0] + 0.5f) * uSize, recipZ);
        RwIm2DVertexSetV(&vertices[i], v + (corner[i][1] + 0.5f) * vSize, recipZ);
    }
    RwIm2DRenderPrimitive(rwPRIMTYPETRIFAN, vertices, 4);
}

void SetTexture(RwTexture *texture, int srcBlend, int dstBlend)
{
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)RwTextureGetRaster(texture));
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)(size_t)srcBlend);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)(size_t)dstBlend);
}

// Phase 7I: the texture states SetTexture changes (raster, filter, address), saved before a 2D effect and put back
// after it, as PortImfxLensflare does. The moon left its clamp to the roads and buildings CClouds::Render is followed
// by, and RWMBR applied it to every texture they bound (tiled UVs flattened to one edge texel)
struct SavedTextureStates
{
    void *raster, *filter, *address;  // zeroed: RWMBR's getter writes an enum (4 bytes) into these 8-byte slots

    SavedTextureStates() : raster(NULL), filter(NULL), address(NULL)
    {
        RwRenderStateGet(rwRENDERSTATETEXTURERASTER, &raster);
        RwRenderStateGet(rwRENDERSTATETEXTUREFILTER, &filter);
        RwRenderStateGet(rwRENDERSTATETEXTUREADDRESS, &address);
    }

    // the address mode first: RWMBR applies it when a raster is bound; the filter then acts on that raster. Mixed U/V
    // modes read back as "no address mode": wrap, the state every pipeline expects
    void Restore() const
    {
        if ((RwTextureAddressMode)(RwInt32)(size_t)address != rwTEXTUREADDRESSNATEXTUREADDRESS)
            RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, address);
        else
            RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSWRAP);
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, raster);
        if (raster)
            RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, filter);
    }
};

void AddWaterDrop()
{
    float scale = PixelScale();
    int marginX = (int)(100.0f * scale), rangeX = RsGlobal.screenWidth - 2 * marginX;
    int rangeY = RsGlobal.screenHeight - 2 * marginX;
    if (rangeX <= 0 || rangeY <= 0)
        return;
    for (int i = 0; i < MAX_WATER_DROPS; i++) {
        if (drops[i].active)
            continue;
        drops[i].active = true;
        drops[i].time = CTimer::GetTimeInMilliseconds();
        drops[i].size = (rand() % 80 + 120) * scale;
        drops[i].x = (float)(rand() % rangeX + marginX);
        drops[i].y = (float)(rand() % rangeY + marginX);
        break;
    }
}

}  // namespace

void PortImfxLoad()
{
    PortImfxUnload();
    if (!PortImfxEnabled())
        return;
    LoadLensflare();
    LoadMoon();
    dropTexture = LoadTexture("imfx/screenwater.png");
}

void PortImfxUnload()
{
    for (std::map<std::string, RwTexture *>::iterator it = loaded.begin(); it != loaded.end(); ++it)
        if (it->second)
            RwTextureDestroy(it->second);
    loaded.clear();
    flare.clear();
    flareTextures.clear();
    moonTexture = NULL;
    dropTexture = NULL;
    PortImfxWaterDropsClean();
}

bool PortImfxProportionalCoronas() { return PortImfxEnabled(); }

bool PortImfxHasLensflare() { return !flare.empty(); }

void PortImfxLensflare(const CVector &coronaPos, const RwV3d &screen)
{
    CColPoint colPoint;
    CEntity *hit;
    CEntity *ignored = CWorld::pIgnoreEntity;
    CWorld::pIgnoreEntity = TheCamera.pTargetEntity;
    bool blocked = CWorld::ProcessLineOfSight(coronaPos, TheCamera.GetPosition(), colPoint, hit, false, true, true,
                                              false, false, false, false, false);
    CWorld::pIgnoreEntity = ignored;
    if (blocked)
        return;

    RwRaster *frameBuffer = RwCameraGetRaster(Scene.camera);
    float halfX = (float)(RwRasterGetWidth(frameBuffer) / 2);
    float halfY = (float)(RwRasterGetHeight(frameBuffer) / 2);
    float scale = PixelScale();
    const float degrees = 57.295776f;

    // what CCoronas::Render had set, put back after: Fix 3 forced the depth test on and left the flare's blend,
    // filter and clamp behind for the coronas still to come
    // zeroed: RWMBR's getter writes an RwBool or an enum (4 bytes) into these 8-byte slots
    void *zTest = NULL, *srcBlend = NULL, *dstBlend = NULL, *raster = NULL, *filter = NULL, *address = NULL;
    RwRenderStateGet(rwRENDERSTATEZTESTENABLE, &zTest);
    RwRenderStateGet(rwRENDERSTATESRCBLEND, &srcBlend);
    RwRenderStateGet(rwRENDERSTATEDESTBLEND, &dstBlend);
    RwRenderStateGet(rwRENDERSTATETEXTURERASTER, &raster);
    RwRenderStateGet(rwRENDERSTATETEXTUREFILTER, &filter);
    RwRenderStateGet(rwRENDERSTATETEXTUREADDRESS, &address);

    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    for (size_t i = 0; i < flare.size(); i++) {
        const gtaind::FlareSprite &sprite = flare[i];
        float x = (screen.x - halfX) * sprite.distance + halfX;
        float y = (screen.y - halfY) * sprite.distance + halfY;
        if (sprite.pointRotate != 0.0f) {
            float a = sprite.pointRotate / degrees;
            float dx = x - screen.x, dy = y - screen.y;
            x = screen.x + dx * cosf(a) + dy * sinf(a);
            y = screen.y - dx * sinf(a) + dy * cosf(a);
        }
        float angle = 0.0f;
        if (sprite.rotation != gtaind::FLARE_NONE) {
            angle = atan2f(y - screen.y, x - screen.x) - 1.5707963f;
            if (sprite.rotation == gtaind::FLARE_IN)
                angle = -angle;
        }
        angle += sprite.angle / degrees;

        SetTexture(flareTextures[i], sprite.srcBlend, sprite.dstBlend);
        DrawQuad(x, y, sprite.width * 4.0f * scale, sprite.height * 4.0f * scale, angle, RwIm2DGetNearScreenZ(),
                 sprite.r, sprite.g, sprite.b, sprite.a, 0.0f, 0.0f, 1.0f, 1.0f);
    }
    // the address mode first: RWMBR applies it when a raster is bound; the filter then acts on that raster
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, zTest);
    if ((RwTextureAddressMode)(RwInt32)(size_t)address != rwTEXTUREADDRESSNATEXTUREADDRESS)
        RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, address);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, raster);
    if (raster)
        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, filter);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, srcBlend);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, dstBlend);
}

bool PortImfxDrawMoon(const RwV3d &screen, int brightness)
{
    if (!moonTexture)
        return false;

    float size = moon.size * 10.0f * (CCoronas::MoonSize * 2.0f + 4.0f) * PixelScale();
    float u, v;
    gtaind::MoonFrame(CClock::GetGameClockDays(), CClock::daysInMonth[(CClock::GetGameClockMonths() + 11) % 12], &u,
                      &v);
    int r = (int)(brightness * moon.r), g = (int)(brightness * moon.g), b = (int)(brightness * moon.b);
    int a = (int)(brightness * moon.a);

    SavedTextureStates saved;  // Phase 7I
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    SetTexture(moonTexture, moon.srcBlend, moon.dstBlend);
    DrawQuad(screen.x, screen.y, size, size, 0.0f, RwIm2DGetFarScreenZ(), r > 255 ? 255 : r, g > 255 ? 255 : g,
             b > 255 ? 255 : b, a > 255 ? 255 : a, u, v, 0.25f, 1.0f / 6.0f);
    saved.Restore();
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDONE);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDONE);
    return true;
}

void PortImfxWaterDropsClean() { memset(drops, 0, sizeof(drops)); }

void PortImfxWaterDropsUpdate()
{
    if (!dropTexture)
        return;

    const CVector &front = TheCamera.Cams[0].Front;
    const CVector &source = TheCamera.Cams[0].Source;
    bool aboveWater = CWeather::UnderWaterness <= 0.0f;

    if (!(rand() % 75) && CWeather::Rain > 0.0f && !CCullZones::PlayerNoRain() && aboveWater && !CGame::currArea) {
        // looking up into the rain
        if (front.z > 0.0f && front.x * front.x + front.y * front.y < 0.8f)
            AddWaterDrop();
    }

    CPlayerPed *ped = FindPlayerPed();
    if (!(rand() % 75) && ped && aboveWater) {
        // in a boat that throws up spray, looking forward
        CVehicle *vehicle = FindPlayerVehicle();
        if (vehicle && front.x * vehicle->GetMatrix().GetForward().x +
                               front.y * vehicle->GetMatrix().GetForward().y >
                           0.0f) {
            for (int i = 0; i < MAX_WAKE_GENERATING_BOATS; i++)
                if (CBoat::apFrameWakeGeneratingBoats[i] == vehicle)
                    AddWaterDrop();
        }
    }

    for (int i = 0; i < MAX_WATER_DROPS; i++)
        if (drops[i].active && CTimer::GetTimeInMilliseconds() - drops[i].time > WATER_DROP_TIME + WATER_DROP_FADE_TIME)
            drops[i].active = false;
}

void PortImfxWaterDropsRender()
{
    if (!dropTexture)
        return;
    bool any = false;
    for (int i = 0; i < MAX_WATER_DROPS; i++)
        any |= drops[i].active;
    if (!any)
        return;

    void *vertexAlpha = NULL, *zTest = NULL, *srcBlend = NULL, *dstBlend = NULL;  // the getter fills 4 of 8 bytes
    RwRenderStateGet(rwRENDERSTATEVERTEXALPHAENABLE, &vertexAlpha);
    RwRenderStateGet(rwRENDERSTATEZTESTENABLE, &zTest);
    RwRenderStateGet(rwRENDERSTATESRCBLEND, &srcBlend);
    RwRenderStateGet(rwRENDERSTATEDESTBLEND, &dstBlend);
    SavedTextureStates saved;  // Phase 7I

    SetTexture(dropTexture, rwBLENDSRCALPHA, rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    for (int i = 0; i < MAX_WATER_DROPS; i++) {
        if (!drops[i].active)
            continue;
        unsigned int age = CTimer::GetTimeInMilliseconds() - drops[i].time;
        int alpha = 255;
        if (age > WATER_DROP_TIME)
            alpha = 255 - (int)((age - WATER_DROP_TIME) * (255.0f / WATER_DROP_FADE_TIME));
        if (alpha < 0)
            alpha = 0;
        DrawQuad(drops[i].x, drops[i].y, drops[i].size, drops[i].size, 0.0f, RwIm2DGetNearScreenZ(), 255, 255, 255,
                 alpha, 0.0f, 0.0f, 1.0f, 1.0f);
    }

    saved.Restore();  // Phase 7I: was the raster cleared, the clamp and filter left
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, vertexAlpha);
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, zTest);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, srcBlend);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, dstBlend);
}
