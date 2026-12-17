// v1.0.1: effect_loader.h
#include "effect_loader.h"

#include "effect_loader_check.h"
#include "modloader.h"
#include "platform.h"

#include "Effects/fxManager.h"
#include "Effects/fxUtils.h"
#include "RwStuff/TxdStore.h"

#include <rtpng.h>
#include <rwcore.h>

#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <string>
#include <vector>

namespace {

// at most this many files of each kind, a texture's longest side, and all the textures' bytes (RGBA): DBALL Z's 90
// PNGs are 181 MB as RGBA at their sizes (two are 3000 pixels square and one 3072), 40 MB with sides of 512
const size_t kMaxFiles = 512;
const int kMaxSide = 512;
const size_t kTextureBudget = 64u * 1024u * 1024u;
// what an effect may take of the effects' pool at most: a .fxs's blueprint is well under its text's size
const uint32 kMinFreeForEffect = 64u * 1024u;
const long kMaxFxsBytes = 1024 * 1024;

std::string GameEffectsFolder()
{
    std::string found = ResolvePath("models/effects");
    if (found.empty())
        return found;
    DIR *dir = opendir(found.c_str());
    if (!dir)
        return std::string();
    closedir(dir);
    return found;
}

std::string ModloaderFolder()
{
    std::string found = ResolvePath("modloader");
    if (found.empty())
        return found;
    DIR *dir = opendir(found.c_str());
    if (!dir)
        return std::string();
    closedir(dir);
    return found;
}

// a PNG as a texture named name, its longest side cut to kMaxSide; NULL if it can't be read
RwTexture *LoadPng(const std::string &path, const std::string &name, size_t *bytes)
{
    RwImage *image = RtPNGImageRead(path.c_str());
    if (!image)
        return NULL;
    RwInt32 width = RwImageGetWidth(image), height = RwImageGetHeight(image);
    RwInt32 longest = width > height ? width : height;
    if (longest > kMaxSide)
    {
        RwInt32 w = (RwInt32)((long long)width * kMaxSide / longest), h = (RwInt32)((long long)height * kMaxSide / longest);
        RwImage *smaller = RwImageCreateResample(image, w > 0 ? w : 1, h > 0 ? h : 1);
        RwImageDestroy(image);
        if (!smaller)
            return NULL;
        image = smaller;
    }
    RwTexture *texture = NULL;
    RwInt32 rasterWidth, rasterHeight, depth, flags;
    if (RwImageFindRasterFormat(image, rwRASTERTYPETEXTURE, &rasterWidth, &rasterHeight, &depth, &flags))
    {
        RwRaster *raster = RwRasterCreate(rasterWidth, rasterHeight, depth, flags);
        if (raster)
        {
            if (RwRasterSetFromImage(raster, image))
                texture = RwTextureCreate(raster);
            if (!texture)
                RwRasterDestroy(raster);
        }
        *bytes = (size_t)rasterWidth * (size_t)rasterHeight * 4u;
    }
    RwImageDestroy(image);
    if (texture)
    {
        RwTextureSetName(texture, name.c_str());
        RwTextureSetFilterMode(texture, rwFILTERLINEAR);
    }
    return texture;
}

bool ReadText(const std::string &path, std::string &out)
{
    FILE *file = fopen(path.c_str(), "rb");
    if (!file)
        return false;
    char buffer[8192];
    size_t got;
    out.clear();
    while ((got = fread(buffer, 1, sizeof(buffer), file)) > 0 && (long)out.size() <= kMaxFxsBytes)
        out.append(buffer, got);
    fclose(file);
    return (long)out.size() <= kMaxFxsBytes;
}

}  // namespace

void PortEffectLoaderLoad(FxManager_c *manager)
{
    if (!manager)
        return;
    std::vector<std::string> pngs, fxs;
    PortFxFindFiles(GameEffectsFolder(), ModloaderFolder(), PortModLoaderIsModEnabled, kMaxFiles, pngs, fxs);
    if (pngs.empty() && fxs.empty())
        return;

    int textures = 0, effects = 0, skipped = 0, logged = 0;
    RwTexDictionary *dictionary = manager->m_txdIndex >= 0 ? CTxdStore::GetTxd(manager->m_txdIndex) : NULL;
    size_t spent = 0;
    for (size_t i = 0; i < pngs.size(); i++)
    {
        std::string name;
        const char *why = NULL;
        size_t bytes = 0;
        if (!dictionary)
            why = "no fx texture dictionary";
        else if (!PortFxTextureName(pngs[i], &name))
            why = "its name is longer than 31 characters";
        else if (RwTexDictionaryFindNamedTexture(dictionary, name.c_str()))
            why = "the effects already have a texture of that name";
        else if (spent >= kTextureBudget)
            why = "over the effect textures' memory budget";
        else
        {
            RwTexture *texture = LoadPng(pngs[i], name, &bytes);
            if (!texture)
                why = "not a PNG the game can read";
            else
            {
                RwTexDictionaryAddTexture(dictionary, texture);
                spent += bytes;
                textures++;
            }
        }
        if (why)
        {
            skipped++;
            if (logged++ < 16)
                fprintf(stderr, "[effectloader] %s skipped: %s\n", pngs[i].c_str(), why);
        }
    }

    for (size_t i = 0; i < fxs.size(); i++)
    {
        std::string text, name, reason;
        int version = 0;
        const char *why = NULL;
        if (!ReadText(fxs[i], text))
            why = "can't be read (or over 1 MB)";
        else if (!PortFxsCheck(text.data(), text.size(), &version, &name, &reason))
            why = reason.c_str();
        else
        {
            char key[64];
            snprintf(key, sizeof(key), "%s", name.c_str());
            if (manager->FindFxSystemBP(key))
                why = "the game already has an effect of that name";
            else if (manager->m_fxMemPool.PortFreeBytes() < kMinFreeForEffect + (uint32)text.size())
                why = "the effects' memory pool is full";
        }
        if (!why)
        {
            char path[1024];
            snprintf(path, sizeof(path), "%s", fxs[i].c_str());
            s_native file = OpenFile(path, "r");
            if (file <= 0)
                why = "can't be opened";
            else
            {
                char line[FX_LINE_LENGTH];
                ReadLine(file, line, FX_LINE_LENGTH);  // FX_SYSTEM_DATA:, as LoadFxProject reads it
                manager->LoadFxSystemBP(path, file);
                CloseFile(file);
                effects++;
            }
        }
        if (why)
        {
            skipped++;
            if (logged++ < 32)
                fprintf(stderr, "[effectloader] %s skipped: %s\n", fxs[i].c_str(), why);
        }
    }
    fprintf(stderr, "[effectloader] loaded %d png textures and %d fxs effects (%d skipped), %u KB of textures\n",
            textures, effects, skipped, (unsigned)(spent / 1024));
}
