// PENGATURAN MOD: the in-game screen that switches ModLoader packs (Options > PENGATURAN MOD, in the main menu and
// the pause menu). It lists modloader/'s pack folders as they are on disk now, keeps the player's switches staged
// until TERAPKAN & RESTART GAME, then writes modloader.ini the way the launcher does (modloader.cpp's
// PortModPacksApply, mod_formats.h's SetModEnabled) and asks the launcher to start the game again: what a pack
// changes (models, data, CLEO, sounds) is read once at start, so a clean process is the only correct way to apply it.
//
// The screen is aScreens[SCR_PORT_MODS] (src/Game/FrontEnd/Menus.cpp). Its entries keep their positions; this file
// fills their actions and texts. Rows 0-7 are a page of packs, entry 8 the next page, 9 apply, 10 back.
#include "FrontEnd/Menus.h"

#include "modloader.h"

#include <stdio.h>
#include <string.h>

#if defined(__ANDROID__)
#include <SDL_system.h>
#endif

// GameActivity starts the launcher's relaunch on it (SDLActivity's COMMAND_USER + 3)
#define PORT_MESSAGE_RELAUNCH 0x8003
// v1.0.0: GameActivity opens its PENGATURAN LAUNCHER dialog over the menu
#define PORT_MESSAGE_OPEN_SETTINGS 0x8004

namespace {

const int kEntryPage = PORT_MODS_ROWS, kEntryApply = PORT_MODS_ROWS + 1, kEntryBack = PORT_MODS_ROWS + 2;
const int kMaxPacks = 512;

unsigned char staged[kMaxPacks];
int packCount;
int page;
bool confirmArmed;

sMenuEntry &Entry(int index)
{
    return aScreens[SCR_PORT_MODS].m_aEntries[index];
}

void SetName(int index, const char *key)
{
    strncpy(Entry(index).m_szName, key, MENU_TEXT_KEY_LENGTH - 1);
    Entry(index).m_szName[MENU_TEXT_KEY_LENGTH - 1] = '\0';
}

int Pages()
{
    return packCount <= PORT_MODS_ROWS ? 1 : (packCount + PORT_MODS_ROWS - 1) / PORT_MODS_ROWS;
}

// the rows of the current page: a pack's row toggles, a row past the last pack is skipped and blank
void Layout()
{
    char key[MENU_TEXT_KEY_LENGTH];
    for (int row = 0; row < PORT_MODS_ROWS; row++) {
        int pack = page * PORT_MODS_ROWS + row;
        snprintf(key, sizeof(key), "PMD_%d", row);
        if (pack < packCount) {
            Entry(row).m_nAction = MENUOPT_PORT_MOD_TOGGLE;
            SetName(row, key);
            // the name as on disk, with a page number on the first row when there are several pages
            char text[96];
            if (row == 0 && Pages() > 1)
                snprintf(text, sizeof(text), "%s  (%d/%d)", PortModPackName(pack), page + 1, Pages());
            else
                snprintf(text, sizeof(text), "%s", PortModPackName(pack));
            PortModLoaderSetText(key, text);
        } else if (row == 0) {
            // no packs: one line that says so, which the cursor passes over
            Entry(row).m_nAction = MENUOPT_SKIP;
            SetName(row, "PMD_NON");
        } else {
            Entry(row).m_nAction = MENUOPT_SKIP;
            SetName(row, "");
        }
    }
    if (packCount > PORT_MODS_ROWS) {
        Entry(kEntryPage).m_nAction = MENUOPT_PORT_MOD_PAGE;
        SetName(kEntryPage, "PMD_NXT");
    } else {
        Entry(kEntryPage).m_nAction = MENUOPT_SKIP;
        SetName(kEntryPage, "");
    }
    SetName(kEntryApply, confirmArmed ? "PMD_CNF" : "PMD_APL");
}

int PackOfEntry(int entry)
{
    if (entry < 0 || entry >= PORT_MODS_ROWS)
        return -1;
    int pack = page * PORT_MODS_ROWS + entry;
    return pack < packCount ? pack : -1;
}

}  // namespace

void PortModsMenuTexts()
{
    PortModLoaderSetText("FEO_PMD", "PENGATURAN MOD");
    PortModLoaderSetText("FET_PMD", "PENGATURAN MOD");
    PortModLoaderSetText("FEO_PLS", "PENGATURAN LAUNCHER");
    PortModLoaderSetText("PMD_NXT", "HALAMAN BERIKUTNYA");
    PortModLoaderSetText("PMD_APL", "TERAPKAN & RESTART GAME");
    PortModLoaderSetText("PMD_CNF", "TEKAN LAGI: PROGRES BELUM DISIMPAN AKAN HILANG");
    PortModLoaderSetText("PMD_NON", "TIDAK ADA PAKET MOD DI FOLDER MODLOADER");
}

int PortModsMenuOpen()
{
    int count = PortModPacksRefresh();
    packCount = count < kMaxPacks ? count : kMaxPacks;
    for (int i = 0; i < packCount; i++)
        staged[i] = PortModPackEnabled(i) ? 1 : 0;
    page = 0;
    confirmArmed = false;
    Layout();
    return packCount > 0 ? 0 : kEntryBack;
}

bool PortModsMenuRowOn(int entry)
{
    int pack = PackOfEntry(entry);
    return pack >= 0 && staged[pack];
}

void PortModsMenuToggle(int entry)
{
    int pack = PackOfEntry(entry);
    if (pack < 0)
        return;
    staged[pack] = !staged[pack];
    // a changed choice needs a new confirmation
    if (confirmArmed) {
        confirmArmed = false;
        Layout();
    }
}

void PortModsMenuNextPage()
{
    page = (page + 1) % Pages();
    Layout();
}

int PortModsMenuApply(bool gameInProgress)
{
    bool changed = false;
    for (int i = 0; i < packCount; i++)
        changed = changed || (staged[i] != 0) != (PortModPackEnabled(i) != 0);
    if (!changed)
        return 0;
    if (gameInProgress && !confirmArmed) {
        confirmArmed = true;
        Layout();
        return 1;
    }
    int written = PortModPacksApply(staged, packCount);
    if (written < 0)
        return -1;
    confirmArmed = false;
    Layout();
    if (written == 0)
        return 0;
#if defined(__ANDROID__)
    // GameActivity opens the launcher, which waits for this process to end and starts the game again
    SDL_AndroidSendMessage(PORT_MESSAGE_RELAUNCH, 1);
#endif
    fprintf(stderr, "PENGATURAN MOD: modloader.ini written, restarting the game\n");
    return 2;
}

// v1.0.0: Options > PENGATURAN LAUNCHER. The settings are the launcher's (SharedPreferences), so the Android overlay
// shows them; a desktop build has no launcher and says so
void PortOpenLauncherSettings()
{
#if defined(__ANDROID__)
    SDL_AndroidSendMessage(PORT_MESSAGE_OPEN_SETTINGS, 1);
    fprintf(stderr, "PENGATURAN LAUNCHER: opened\n");
#else
    fprintf(stderr, "PENGATURAN LAUNCHER: only on Android\n");
#endif
}
