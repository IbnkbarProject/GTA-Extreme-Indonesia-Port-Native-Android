// ahead of AudioEngine.h's handlingMgr.h: the original's file works out MIN_HORIZONTAL_ACCEL first (84ef20)
#include "../Core/Camera.h"
#include "menusystem.h"
#include "Frontend.h"
#include "hud_colour.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Core/Pad.h"
#include "../Core/Timer.h"
#include "../Maths/Rect.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Renderer/font.h"
#include "../Renderer/sprite2d.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"

#include <string.h>

// The numbers left bare in this file (#4452): the item and column subscripts go with their own parameters (Item4,
// active5...), and the colours are CRGBA components (the menus' 225 grey, the windows' black at 190 alpha, full alpha),
// as Android writes them.

// in the reverse of the original's .bss order, as the precompiled header lays out the last defined first
int8 CMenuSystem::CurrentMenuInUse;
bool8 CMenuSystem::MenuInUse[MAX_NUM_MENUS];
uint8 CMenuSystem::num_menus_in_use;

CSelectableMenu *MenuNumber[MAX_NUM_MENUS];
#if defined(PLATFORM_LINUX)
#include <stdio.h>
static bool PortValidMenu(int id)
{
    return id >= 0 && id < MAX_NUM_MENUS && CMenuSystem::MenuInUse[id] && MenuNumber[id];
}

static int PortFreeMenu()
{
    for (int i = 0; i < MAX_NUM_MENUS; ++i)
        if (!CMenuSystem::MenuInUse[i]) return i;
    return -1;
}

static void PortMenuLabel(char *out, const char *label)
{
    strncpy(out, label ? label : "", MENU_ITEM_TEXT_LENGTH - 1);
    out[MENU_ITEM_TEXT_LENGTH - 1] = 0;
}

static void PortSelectRow(CSelectableMenu *menu, int direction)
{
    int count = menu->TotalItemsInThisMenu;
    int row = menu->CurrentSelectedItem;
    menu->CurrentSelectedItem = 0;
    if (count <= 0 || count > MAX_MENU_ITEMS) return;
    if (row < 0 || row >= count) row = 0;
    if (!direction) { direction = 1; --row; }
    for (int n = 0; n < count; ++n)
    {
        row = (row + direction + count) % count;
        if (menu->ItemActive[row] && menu->Item[0][row][0])
        {
            menu->CurrentSelectedItem = row;
            break;
        }
    }
}
#endif

void CMenuSystem::Initialise()
{
    for (uint32 i = 0; i < MAX_NUM_MENUS; i++)
    {
        if (MenuInUse[i])
            SwitchOffMenu(i);
    }

    CurrentMenuInUse = 0;
}

uint8 CMenuSystem::CreateNewMenu(uint8 type, char *Header, float x, float y, float column_size, uint8 num_columns,
                                 bool8 input, bool8 border, uint8 orientation)
{
    uint8 this_menu_id;
#if defined(PLATFORM_LINUX)
    int slot = PortFreeMenu();
    if (slot < 0)
    {
        slot = MAX_NUM_MENUS - 1;
        fprintf(stderr, "[mpack] menu slots full, replacing %d\n", slot);
        SwitchOffMenu(slot);
    }
    this_menu_id = slot;
#else
    this_menu_id = NumMenusInUse();
#endif
    uint8 count;

#if defined(PLATFORM_LINUX)
    MenuNumber[this_menu_id] = new CSelectableMenu();
#else
    MenuNumber[this_menu_id] = new CSelectableMenu;
#endif

    MenuInUse[this_menu_id] = true;
    MenuNumber[this_menu_id]->type = type;

    switch (type)
    {
    case MENU_TYPE_STANDARD:
        MenuNumber[this_menu_id]->TotalItemsInThisMenu = 0;
        MenuNumber[this_menu_id]->TotalColumnsInThisMenu = num_columns < MAX_MENU_COLUMNS ? num_columns : MAX_MENU_COLUMNS;
        MenuNumber[this_menu_id]->CurrentSelectedItem = 0;
        MenuNumber[this_menu_id]->InputEnabled = input;
        MenuNumber[this_menu_id]->UseDPad = true;
        MenuNumber[this_menu_id]->x_pos = x;
        MenuNumber[this_menu_id]->y_pos = y;
        MenuNumber[this_menu_id]->border = border;

        if (Header)
#if defined(PLATFORM_LINUX)
            PortMenuLabel(MenuNumber[this_menu_id]->MainHeader, Header);
#else
            strcpy(MenuNumber[this_menu_id]->MainHeader, Header);
#endif
        else
            MenuNumber[this_menu_id]->MainHeader[0] = 0;

        MenuNumber[this_menu_id]->CurrentOptionInUse = MENU_NONE;

        ActivateItems(this_menu_id, true, true, true, true, true, true, true, true, true, true, true, true);

        for (count = 0; count < MAX_MENU_COLUMNS; count++)
        {
            MenuNumber[this_menu_id]->ColumnSize[count] = column_size;
            MenuNumber[this_menu_id]->ItemOrientation[count] = orientation;
            MenuNumber[this_menu_id]->HeaderOrientation[count] = -1;
            MenuNumber[this_menu_id]->ColumnHeader[count][0] = 0;

            for (uint8 c = 0; c < MAX_MENU_ITEMS; c++)
            {
                MenuNumber[this_menu_id]->Item[count][c][0] = 0;
                MenuNumber[this_menu_id]->ItemHighlight[c] = false;
            }
        }
        break;
    case MENU_TYPE_GRID:
        MenuNumber[this_menu_id]->ColumnSize[0] = column_size;
        MenuNumber[this_menu_id]->border = border;
        MenuNumber[this_menu_id]->InputEnabled = input;
        MenuNumber[this_menu_id]->UseDPad = true;
        MenuNumber[this_menu_id]->TotalColumnsInThisMenu = num_columns < MAX_GRID_COLUMNS ? num_columns : MAX_GRID_COLUMNS;
        MenuNumber[this_menu_id]->x_pos = x;
        MenuNumber[this_menu_id]->y_pos = y;
        MenuNumber[this_menu_id]->CurrentOptionInUse = MENU_NONE;
        MenuNumber[this_menu_id]->CurrentSelectedItem = 0;
        MenuNumber[this_menu_id]->TotalItemsInThisMenu =
            MenuNumber[this_menu_id]->TotalColumnsInThisMenu * MenuNumber[this_menu_id]->TotalColumnsInThisMenu;

        FillGridWithCarColours(this_menu_id);
        break;
    }

    num_menus_in_use++;

    return this_menu_id;
}

void CMenuSystem::SwitchOffMenu(uint8 id)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id)) return;
#endif
    if (MenuInUse[id])
    {
        delete MenuNumber[id];
#if defined(PLATFORM_LINUX)
        MenuNumber[id] = NULL;
#endif
        num_menus_in_use--;
        MenuInUse[id] = false;

        CurrentMenuInUse = 0;
#if defined(PLATFORM_LINUX)
        while (CurrentMenuInUse < MAX_NUM_MENUS && !MenuInUse[CurrentMenuInUse])
#else
        while (!MenuInUse[CurrentMenuInUse] && CurrentMenuInUse < MAX_NUM_MENUS)
#endif
            CurrentMenuInUse++;

        if (CurrentMenuInUse == MAX_NUM_MENUS)
            CurrentMenuInUse = 0;
    }
}

void CMenuSystem::Process(int8 menu_num)
{
    if (menu_num == MENU_NONE)
    {
        for (uint8 count = 0; count < MAX_NUM_MENUS; count++)
        {
            if (count != CurrentMenuInUse)
            {
                if (MenuInUse[count])
                    Display(count, false);
            }
        }

#if defined(PLATFORM_LINUX)
        if (PortValidMenu(CurrentMenuInUse))
#else
        if (MenuInUse[CurrentMenuInUse])
#endif
        {
            Display(CurrentMenuInUse, true);

            if (MenuNumber[CurrentMenuInUse]->InputEnabled)
                Input(CurrentMenuInUse);
        }
    }
    else
    {
#if defined(PLATFORM_LINUX)
        if (PortValidMenu(menu_num))
#else
        if (MenuInUse[menu_num])
#endif
        {
            Display(menu_num, true);

            if (MenuNumber[menu_num]->InputEnabled)
                Input(menu_num);
        }
    }
}

int8 CMenuSystem::CheckForAccept(uint8 id)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id)) return MENU_NONE;
#endif
    if (MenuInUse[id])
        return MenuNumber[id]->CurrentOptionInUse;

    return MENU_NONE;
}

int8 CMenuSystem::CheckForSelected(uint8 id)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id)) return MENU_NONE;
#endif
    if (MenuInUse[id])
        return MenuNumber[id]->CurrentSelectedItem;

    return MENU_NONE;
}

void CMenuSystem::Input(uint8 id)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id)) return;
#endif
    switch (MenuNumber[id]->type)
    {
    case MENU_TYPE_STANDARD:
        InputStandardMenu(id);
        break;
    case MENU_TYPE_GRID:
        InputGridMenu(id);
        break;
    }
}

// Each direction steps once and then keeps stepping while the item is inactive or blank: as a do-while, cl rotates the
// loop and keeps the item's address in edi, where the original reloads the menu each time
void CMenuSystem::InputStandardMenu(uint8 id)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id)) return;
#endif
#if defined(PLATFORM_LINUX)
    if (!MenuNumber[id]->TotalItemsInThisMenu) return;
    CurrentMenuInUse = id;
    PortSelectRow(MenuNumber[id], 0);
#else
    if (CurrentMenuInUse < 0)
        CurrentMenuInUse = MAX_NUM_MENUS - 1;
    while (!MenuInUse[CurrentMenuInUse] && CurrentMenuInUse > 0)
        CurrentMenuInUse--;

    if (CurrentMenuInUse >= MAX_NUM_MENUS)
        CurrentMenuInUse = 0;
    while (!MenuInUse[CurrentMenuInUse] && CurrentMenuInUse < MAX_NUM_MENUS)
        CurrentMenuInUse++;
#endif

    if (CPad::GetPad(0)->ButtonTriangleJustDown())
    {
        if (TIMER_NOT_PAUSED)
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_BACK, 0.0f, 1.0f);
    }

    if (CPad::GetPad(0)->ButtonCrossJustDown() ||
        (TIMER_PAUSED && CPad::GetPad(0)->NewKeyState.kENTER &&
         !CPad::GetPad(0)->OldKeyState.kENTER))
    {
        if (TIMER_NOT_PAUSED)
            AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_SELECT, 0.0f, 1.0f);

        if (MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem])
            MenuNumber[id]->CurrentOptionInUse = MenuNumber[id]->CurrentSelectedItem;
    }

    if (MenuNumber[id]->CurrentOptionInUse != MenuNumber[id]->CurrentSelectedItem)
        MenuNumber[id]->CurrentOptionInUse = MENU_NONE;

    if (MenuNumber[id]->TotalItemsInThisMenu <= 1)
        return;

    if (CPad::GetPad(0)->GetAnaloguePadUp() ||
        (MenuNumber[id]->UseDPad && CPad::GetPad(0)->DPadUpJustDown()) ||
        (TIMER_PAUSED && CPad::GetPad(0)->NewKeyState.kUP && !CPad::GetPad(0)->OldKeyState.kUP))
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
#if defined(PLATFORM_LINUX)
        PortSelectRow(MenuNumber[id], -1);
#else
        MenuNumber[id]->CurrentSelectedItem--;
        while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
                !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
               MenuNumber[id]->CurrentSelectedItem >= 0)
            MenuNumber[id]->CurrentSelectedItem--;
#endif
    }

    if (CPad::GetPad(0)->GetAnaloguePadDown() ||
        (MenuNumber[id]->UseDPad && CPad::GetPad(0)->DPadDownJustDown()) ||
        (TIMER_PAUSED && CPad::GetPad(0)->NewKeyState.kDOWN && !CPad::GetPad(0)->OldKeyState.kDOWN))
    {
        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_HIGHLIGHT, 0.0f, 1.0f);
#if defined(PLATFORM_LINUX)
        PortSelectRow(MenuNumber[id], 1);
#else
        MenuNumber[id]->CurrentSelectedItem++;
        while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
                !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
               MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu)
            MenuNumber[id]->CurrentSelectedItem++;
    }

    if (MenuNumber[id]->CurrentSelectedItem < 0)
    {
        MenuNumber[id]->CurrentSelectedItem = MenuNumber[id]->TotalItemsInThisMenu - 1;
        while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
                !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
               MenuNumber[id]->CurrentSelectedItem >= 0)
            MenuNumber[id]->CurrentSelectedItem--;
    }

    if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalItemsInThisMenu)
    {
        MenuNumber[id]->CurrentSelectedItem = 0;
        while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
                !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
               MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu)
            MenuNumber[id]->CurrentSelectedItem++;
#endif
    }
}

void CMenuSystem::InputGridMenu(uint8 id)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id) || !MenuNumber[id]->TotalItemsInThisMenu) return;
#endif
    if (CPad::GetPad(0)->ButtonCrossJustDown() ||
        (TIMER_PAUSED && CPad::GetPad(0)->NewKeyState.kENTER &&
         !CPad::GetPad(0)->OldKeyState.kENTER))
    {
#if defined(PLATFORM_LINUX)
        if (MenuNumber[id]->CurrentSelectedItem >= 0 &&
            MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu)
#else
        if (MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem])
#endif
            MenuNumber[id]->CurrentOptionInUse = MenuNumber[id]->CurrentSelectedItem;
    }

    if (MenuNumber[id]->CurrentOptionInUse != MenuNumber[id]->CurrentSelectedItem)
        MenuNumber[id]->CurrentOptionInUse = MENU_NONE;

    if (CPad::GetPad(0)->GetAnaloguePadUp() ||
        (MenuNumber[id]->UseDPad && CPad::GetPad(0)->DPadUpJustDown()))
    {
        if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalColumnsInThisMenu)
            MenuNumber[id]->CurrentSelectedItem -= MenuNumber[id]->TotalColumnsInThisMenu;
    }

    if (CPad::GetPad(0)->GetAnaloguePadDown() ||
        (MenuNumber[id]->UseDPad && CPad::GetPad(0)->DPadDownJustDown()))
    {
        if (MenuNumber[id]->CurrentSelectedItem <
            MenuNumber[id]->TotalItemsInThisMenu - MenuNumber[id]->TotalColumnsInThisMenu)
            MenuNumber[id]->CurrentSelectedItem += MenuNumber[id]->TotalColumnsInThisMenu;
    }

    if (CPad::GetPad(0)->GetAnaloguePadLeft() ||
        (MenuNumber[id]->UseDPad && CPad::GetPad(0)->DPadLeftJustDown()))
    {
        if (MenuNumber[id]->CurrentSelectedItem > 0)
            MenuNumber[id]->CurrentSelectedItem--;
    }

    if (CPad::GetPad(0)->GetAnaloguePadRight() ||
        (MenuNumber[id]->UseDPad && CPad::GetPad(0)->DPadRightJustDown()))
    {
        if (MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu - 1)
            MenuNumber[id]->CurrentSelectedItem++;
    }
}

void CMenuSystem::Display(uint8 id, bool8 selected)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id)) return;
#endif
    switch (MenuNumber[id]->type)
    {
    case MENU_TYPE_STANDARD:
        DisplayStandardMenu(id, selected);
        break;
    case MENU_TYPE_GRID:
        DisplayGridMenu(id, selected);
        break;
    }
}

// Android's with PC's scales (the text's 0.52 width, a 0.05 shrinking step) and PC's InsertPlayerControlKeysInString
// call; the HudColour indexes are PC's (no NEWBLUE).
void CMenuSystem::DisplayStandardMenu(uint8 id, bool8 selected)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id)) return;
#endif
    uint8 colour_fade = 0;
    uint16 y = MENU_FIRST_ROW_Y * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT));

    if (!selected)
        colour_fade = MENU_UNSELECTED_FADE;

    if (MenuNumber[id]->border)
    {
        uint8 adjust_value;
        uint16 total_col_size = 0;

        adjust_value = MENU_BORDER_EXTRA_HEIGHT;

        for (uint8 Column = 0; Column < MenuNumber[id]->TotalColumnsInThisMenu; Column++)
        {
            total_col_size += MenuNumber[id]->ColumnSize[Column];

            if (MenuNumber[id]->ColumnHeader[Column][0])
            {
                adjust_value = MENU_BORDER_EXTRA_HEIGHT_HEADERS;
                y = MENU_FIRST_ROW_Y_HEADERS * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT));
            }
        }

        FrontEndMenuManager.DrawWindow(
            CRect(MenuNumber[id]->x_pos, MenuNumber[id]->y_pos,
                  MenuNumber[id]->x_pos +
                      MENU_BORDER_EXTRA_WIDTH * (RsGlobal.screenWidth * (1.0f / DEFAULT_HUD_WIDTH)) + total_col_size,
                  MenuNumber[id]->y_pos +
                      ((MENU_ROW_HEIGHT * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT))) *
                       MenuNumber[id]->TotalItemsInThisMenu) +
                      (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)) * adjust_value),
            MenuNumber[id]->MainHeader, colour_fade, CRGBA(0, 0, 0, 190), SWIRLS_NONE, true);
    }

    CFont::SetFontStyle(FO_FONT_STYLE_STANDARD);
    CFont::SetScale(MENU_TEXT_SCALE * (RsGlobal.screenWidth * (1.0f / DEFAULT_HUD_WIDTH)),
                    (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)));
    CFont::SetDropShadowPosition(2);
    CFont::SetDropColor(CRGBA(0, 0, 0, 255));
    CFont::SetOrientation(FO_CENTRE);

    for (uint8 Column = 0; Column < MenuNumber[id]->TotalColumnsInThisMenu; Column++)
    {
        if (MenuNumber[id]->ColumnHeader[Column][0])
        {
            uint8 CurrentOrientation;
            if (MenuNumber[id]->HeaderOrientation[Column] < 0)
                CurrentOrientation = MenuNumber[id]->ItemOrientation[Column];
            else
                CurrentOrientation = MenuNumber[id]->HeaderOrientation[Column];

            CFont::SetOrientation(CurrentOrientation);
            CFont::SetColor(CRGBA(225 - colour_fade, 225 - colour_fade, 225 - colour_fade, 255));

            uint16 total_column_width = 0;

            for (uint8 c = 0; c < Column; c++)
                total_column_width += MenuNumber[id]->ColumnSize[c];

            switch (CurrentOrientation)
            {
            case FO_RIGHT:
                CFont::PrintString(MenuNumber[id]->x_pos +
                                       MENU_TEXT_X_OFFSET * (RsGlobal.screenWidth * (1.0f / DEFAULT_HUD_WIDTH)) +
                                       total_column_width + MenuNumber[id]->ColumnSize[Column],
                                   MenuNumber[id]->y_pos +
                                       MENU_HEADER_Y * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)),
                                   TheText.Get(MenuNumber[id]->ColumnHeader[Column]));
                break;
            case FO_CENTRE:
                CFont::PrintString(MenuNumber[id]->x_pos +
                                       MENU_TEXT_X_OFFSET * (RsGlobal.screenWidth * (1.0f / DEFAULT_HUD_WIDTH)) +
                                       total_column_width + MenuNumber[id]->ColumnSize[Column] * 0.5f,
                                   MenuNumber[id]->y_pos +
                                       MENU_HEADER_Y * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)),
                                   TheText.Get(MenuNumber[id]->ColumnHeader[Column]));
                break;
            default:
                CFont::PrintString(MenuNumber[id]->x_pos +
                                       MENU_TEXT_X_OFFSET * (RsGlobal.screenWidth * (1.0f / DEFAULT_HUD_WIDTH)) +
                                       total_column_width,
                                   MenuNumber[id]->y_pos +
                                       MENU_HEADER_Y * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)),
                                   TheText.Get(MenuNumber[id]->ColumnHeader[Column]));
                break;
            }
        }
    }

    for (uint8 count = 0; count < MenuNumber[id]->TotalItemsInThisMenu; count++)
    {
        for (uint8 Column = 0; Column < MenuNumber[id]->TotalColumnsInThisMenu; Column++)
        {
            if (MenuNumber[id]->Item[Column][count][0])
            {
                if (MenuNumber[id]->InputEnabled)
                {
                    if (count == MenuNumber[id]->CurrentSelectedItem && MenuNumber[id]->ItemActive[count])
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_LIGHTBLUE].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_LIGHTBLUE].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_LIGHTBLUE].blue - colour_fade, 255));
                    else if (MenuNumber[id]->ItemHighlight[count])
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_GREEN].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREEN].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREEN].blue - colour_fade, 255));
                    else if (MenuNumber[id]->ItemActive[count])
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].blue - colour_fade, 255));
                    else
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_GREY].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREY].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREY].blue - colour_fade, 255));
                }
                else
                {
                    if (MenuNumber[id]->ItemHighlight[count])
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_GREEN].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREEN].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_GREEN].blue - colour_fade, 255));
                    else if (MenuNumber[id]->ItemActive[count])
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_LIGHTBLUE].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_LIGHTBLUE].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_LIGHTBLUE].blue - colour_fade, 255));
                    else
                        CFont::SetColor(CRGBA(HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].red - colour_fade,
                                              HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].green - colour_fade,
                                              HudColour.value[HUD_COLOUR_DARKBLUE_FRONTEND].blue - colour_fade, 255));
                }

                if (MenuNumber[id]->Item[Column][count][0])
                {
                    char TempString[400];
                    CMessages::InsertNumberInString(TheText.Get(MenuNumber[id]->Item[Column][count]),
                                                    MenuNumber[id]->FirstNumberToInsert[Column][count],
                                                    MenuNumber[id]->SecondNumberToInsert[Column][count], -1, -1, -1, -1,
                                                    TempString);

                    CFont::SetOrientation(MenuNumber[id]->ItemOrientation[Column]);
                    CMessages::InsertPlayerControlKeysInString(TempString);

                    float adptsize = MENU_TEXT_SCALE;
                    CFont::SetScale(MENU_TEXT_SCALE * (RsGlobal.screenWidth * (1.0f / DEFAULT_HUD_WIDTH)),
                                    RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT));

                    float width = CFont::GetStringWidth(TempString, true, false);
                    while (width > MenuNumber[id]->ColumnSize[Column])
                    {
                        adptsize -= MENU_TEXT_SCALE_STEP;
                        CFont::SetScale(adptsize * (RsGlobal.screenWidth * (1.0f / DEFAULT_HUD_WIDTH)),
                                        RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT));
                        width = CFont::GetStringWidth(TempString, true, false);
                    }

                    uint16 total_column_width = 0;

                    for (uint8 c = 0; c < Column; c++)
                        total_column_width += MenuNumber[id]->ColumnSize[c];

                    switch (MenuNumber[id]->ItemOrientation[Column])
                    {
                    case FO_RIGHT:
                        CFont::PrintString(MenuNumber[id]->x_pos +
                                               MENU_TEXT_X_OFFSET *
                                                   (RsGlobal.screenWidth * (1.0f / DEFAULT_HUD_WIDTH)) +
                                               total_column_width + MenuNumber[id]->ColumnSize[Column],
                                           MenuNumber[id]->y_pos + y, TempString);
                        break;
                    case FO_CENTRE:
                        CFont::PrintString(MenuNumber[id]->x_pos +
                                               MENU_TEXT_X_OFFSET *
                                                   (RsGlobal.screenWidth * (1.0f / DEFAULT_HUD_WIDTH)) +
                                               total_column_width + MenuNumber[id]->ColumnSize[Column] * 0.5f,
                                           MenuNumber[id]->y_pos + y, TempString);
                        break;
                    default:
                        CFont::PrintString(MenuNumber[id]->x_pos +
                                               MENU_TEXT_X_OFFSET *
                                                   (RsGlobal.screenWidth * (1.0f / DEFAULT_HUD_WIDTH)) +
                                               total_column_width,
                                           MenuNumber[id]->y_pos + y, TempString);
                        break;
                    }
                }
            }
        }

        y += MENU_ROW_HEIGHT * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT));
    }
}

void CMenuSystem::DisplayGridMenu(uint8 id, bool8 selected)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id)) return;
#endif
    uint8 colour_fade = 0;
    uint16 y;

    if (!selected)
        colour_fade = MENU_UNSELECTED_FADE;

    if (MenuNumber[id]->border)
    {
        uint8 adjust_value = MENU_BORDER_EXTRA_HEIGHT;  // DWARF: const 50, unused

        FrontEndMenuManager.DrawWindow(
            CRect(MenuNumber[id]->x_pos, MenuNumber[id]->y_pos,
                  MenuNumber[id]->x_pos + MenuNumber[id]->ColumnSize[0] * MenuNumber[id]->TotalColumnsInThisMenu,
                  MenuNumber[id]->y_pos + MenuNumber[id]->ColumnSize[0] * MenuNumber[id]->TotalColumnsInThisMenu),
            NULL, colour_fade, CRGBA(0, 0, 0, 190), SWIRLS_NONE, true);
    }

    uint8 colour_count = 0;
    for (uint8 Row = 0; Row < MenuNumber[id]->TotalColumnsInThisMenu; Row++)
    {
        for (uint8 Column = 0; Column < MenuNumber[id]->TotalColumnsInThisMenu; Column++)
        {
            RwRGBA col = CVehicleModelInfo::GetVehicleColour(MenuNumber[id]->CarColsNum[colour_count]);

            if (colour_count == MenuNumber[id]->CurrentSelectedItem)
            {
                CSprite2d::DrawRect(
                    CRect(MenuNumber[id]->x_pos + MenuNumber[id]->ColumnSize[0] * Column,
                          MenuNumber[id]->y_pos + MenuNumber[id]->ColumnSize[0] * Row,
                          MenuNumber[id]->x_pos + MenuNumber[id]->ColumnSize[0] +
                              MenuNumber[id]->ColumnSize[0] * Column,
                          MenuNumber[id]->y_pos + MenuNumber[id]->ColumnSize[0] + MenuNumber[id]->ColumnSize[0] * Row),
                    CRGBA(225, 225, 225, 255));
            }

            CSprite2d::DrawRect(CRect(MenuNumber[id]->x_pos +
                                          GRID_SWATCH_INSET * (RsGlobal.screenWidth * (1.0f / DEFAULT_HUD_WIDTH)) +
                                          MenuNumber[id]->ColumnSize[0] * Column,
                                      (MenuNumber[id]->y_pos +
                                       GRID_SWATCH_INSET * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)) +
                                       MenuNumber[id]->ColumnSize[0] * Row),
                                      MenuNumber[id]->x_pos + MenuNumber[id]->ColumnSize[0] -
                                          GRID_SWATCH_INSET * (RsGlobal.screenWidth * (1.0f / DEFAULT_HUD_WIDTH)) +
                                          MenuNumber[id]->ColumnSize[0] * Column,
                                      MenuNumber[id]->y_pos + MenuNumber[id]->ColumnSize[0] -
                                          GRID_SWATCH_INSET * (RsGlobal.screenHeight * (1.0f / DEFAULT_HUD_HEIGHT)) +
                                          MenuNumber[id]->ColumnSize[0] * Row),
                                CRGBA(col.red, col.green, col.blue, 255));

            colour_count++;
        }
    }
}

void CMenuSystem::ActivateItems(uint8 id, bool8 active1, bool8 active2, bool8 active3, bool8 active4, bool8 active5,
                                bool8 active6, bool8 active7, bool8 active8, bool8 active9, bool8 active10,
                                bool8 active11, bool8 active12)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id)) return;
#endif
    MenuNumber[id]->ItemActive[0] = active1;
    MenuNumber[id]->ItemActive[1] = active2;
    MenuNumber[id]->ItemActive[2] = active3;
    MenuNumber[id]->ItemActive[3] = active4;
    MenuNumber[id]->ItemActive[4] = active5;
    MenuNumber[id]->ItemActive[5] = active6;
    MenuNumber[id]->ItemActive[6] = active7;
    MenuNumber[id]->ItemActive[7] = active8;
    MenuNumber[id]->ItemActive[8] = active9;
    MenuNumber[id]->ItemActive[9] = active10;
    MenuNumber[id]->ItemActive[10] = active11;
    MenuNumber[id]->ItemActive[11] = active12;

#if defined(PLATFORM_LINUX)
    PortSelectRow(MenuNumber[id], 0);
#else
    while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
            !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
           MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu)
        MenuNumber[id]->CurrentSelectedItem++;

    if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalItemsInThisMenu)
    {
        MenuNumber[id]->CurrentSelectedItem = 0;

        while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
                !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
               MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu)
            MenuNumber[id]->CurrentSelectedItem++;
    }

    if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalItemsInThisMenu)
        MenuNumber[id]->CurrentSelectedItem = 0;
#endif
}

void CMenuSystem::ActivateOneItem(uint8 id, uint8 item, bool8 active)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id) || item >= MAX_MENU_ITEMS) return;
#endif
    MenuNumber[id]->ItemActive[item] = active;

#if defined(PLATFORM_LINUX)
    PortSelectRow(MenuNumber[id], 0);
#else
    while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
            !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
           MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu)
        MenuNumber[id]->CurrentSelectedItem++;

    if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalItemsInThisMenu)
    {
        MenuNumber[id]->CurrentSelectedItem = 0;

        while ((!MenuNumber[id]->ItemActive[MenuNumber[id]->CurrentSelectedItem] ||
                !MenuNumber[id]->Item[0][MenuNumber[id]->CurrentSelectedItem][0]) &&
               MenuNumber[id]->CurrentSelectedItem < MenuNumber[id]->TotalItemsInThisMenu)
            MenuNumber[id]->CurrentSelectedItem++;
    }

    if (MenuNumber[id]->CurrentSelectedItem >= MenuNumber[id]->TotalItemsInThisMenu)
        MenuNumber[id]->CurrentSelectedItem = 0;
#endif
}

void CMenuSystem::HighlightOneItem(uint8 id, uint8 item, bool8 highlight)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id) || item >= MAX_MENU_ITEMS) return;
#endif
    MenuNumber[id]->ItemHighlight[item] = highlight;
    MenuNumber[id]->ItemActive[item] = true;
}

void CMenuSystem::SetColumnHeader(uint8 id, uint8 column, char *Item)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id) || column >= MAX_MENU_COLUMNS) return;
#endif
    if (Item)
#if defined(PLATFORM_LINUX)
        PortMenuLabel(MenuNumber[id]->ColumnHeader[column], Item);
#else
        strcpy(MenuNumber[id]->ColumnHeader[column], Item);
#endif
    else
        MenuNumber[id]->ColumnHeader[column][0] = 0;
}

void CMenuSystem::SetDPadInput(uint8 id, bool8 input)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id)) return;
#endif
    MenuNumber[id]->UseDPad = input;
}

void CMenuSystem::GetMenuPosition(uint8 id, float *x, float *y)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id)) return;
#endif
    *x = MenuNumber[id]->x_pos;
    *y = MenuNumber[id]->y_pos;
}

void CMenuSystem::InsertOneMenuItem(uint8 id, uint8 column, uint8 item, char *Item)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id) || column >= MAX_MENU_COLUMNS || item >= MAX_MENU_ITEMS) return;
#endif
    if (Item)
#if defined(PLATFORM_LINUX)
        PortMenuLabel(MenuNumber[id]->Item[column][item], Item);
#else
        strcpy(MenuNumber[id]->Item[column][item], Item);
#endif
    else
        MenuNumber[id]->Item[column][item][0] = 0;

    MenuNumber[id]->FirstNumberToInsert[column][item] = -1;
    MenuNumber[id]->SecondNumberToInsert[column][item] = -1;

    uint8 temp_count = 0;
    MenuNumber[id]->TotalItemsInThisMenu = 0;
    for (uint8 c = 0; c < MAX_MENU_ITEMS; c++)
    {
        temp_count++;

        if (MenuNumber[id]->Item[0][c][0])
        {
            MenuNumber[id]->TotalItemsInThisMenu += temp_count;
            temp_count = 0;
        }
    }
}

void CMenuSystem::InsertOneMenuItemWithNumber(UInt8 MenuIndex, UInt8 ColumnIndex, UInt8 RowIndex, char *String,
                                              Int32 FirstNumber, Int32 SecondNumber)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(MenuIndex) || ColumnIndex >= MAX_MENU_COLUMNS || RowIndex >= MAX_MENU_ITEMS) return;
#endif
    if (String)
#if defined(PLATFORM_LINUX)
        PortMenuLabel(MenuNumber[MenuIndex]->Item[ColumnIndex][RowIndex], String);
#else
        strcpy(MenuNumber[MenuIndex]->Item[ColumnIndex][RowIndex], String);
#endif
    else
        MenuNumber[MenuIndex]->Item[ColumnIndex][RowIndex][0] = 0;

    MenuNumber[MenuIndex]->FirstNumberToInsert[ColumnIndex][RowIndex] = FirstNumber;
    MenuNumber[MenuIndex]->SecondNumberToInsert[ColumnIndex][RowIndex] = SecondNumber;

    uint8 temp_count = 0;
    MenuNumber[MenuIndex]->TotalItemsInThisMenu = 0;
    for (uint8 c = 0; c < MAX_MENU_ITEMS; c++)
    {
        temp_count++;

        if (MenuNumber[MenuIndex]->Item[0][c][0])
        {
            MenuNumber[MenuIndex]->TotalItemsInThisMenu += temp_count;
            temp_count = 0;
        }
    }
}

void CMenuSystem::InsertMenu(uint8 id, uint8 column, char *Header, char *Item1, char *Item2, char *Item3, char *Item4,
                             char *Item5, char *Item6, char *Item7, char *Item8, char *Item9, char *Item10,
                             char *Item11, char *Item12)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id) || column >= MAX_MENU_COLUMNS) return;
#endif
    UInt8 row_loop;

    if (Header)
#if defined(PLATFORM_LINUX)
        PortMenuLabel(MenuNumber[id]->ColumnHeader[column], Header);
#else
        strcpy(MenuNumber[id]->ColumnHeader[column], Header);
#endif
    else
        MenuNumber[id]->ColumnHeader[column][0] = 0;

    if (Item1)
#if defined(PLATFORM_LINUX)
        PortMenuLabel(MenuNumber[id]->Item[column][0], Item1);
#else
        strcpy(MenuNumber[id]->Item[column][0], Item1);
#endif
    else
        MenuNumber[id]->Item[column][0][0] = 0;
    if (Item2)
#if defined(PLATFORM_LINUX)
        PortMenuLabel(MenuNumber[id]->Item[column][1], Item2);
#else
        strcpy(MenuNumber[id]->Item[column][1], Item2);
#endif
    else
        MenuNumber[id]->Item[column][1][0] = 0;
    if (Item3)
#if defined(PLATFORM_LINUX)
        PortMenuLabel(MenuNumber[id]->Item[column][2], Item3);
#else
        strcpy(MenuNumber[id]->Item[column][2], Item3);
#endif
    else
        MenuNumber[id]->Item[column][2][0] = 0;
    if (Item4)
#if defined(PLATFORM_LINUX)
        PortMenuLabel(MenuNumber[id]->Item[column][3], Item4);
#else
        strcpy(MenuNumber[id]->Item[column][3], Item4);
#endif
    else
        MenuNumber[id]->Item[column][3][0] = 0;
    if (Item5)
#if defined(PLATFORM_LINUX)
        PortMenuLabel(MenuNumber[id]->Item[column][4], Item5);
#else
        strcpy(MenuNumber[id]->Item[column][4], Item5);
#endif
    else
        MenuNumber[id]->Item[column][4][0] = 0;
    if (Item6)
#if defined(PLATFORM_LINUX)
        PortMenuLabel(MenuNumber[id]->Item[column][5], Item6);
#else
        strcpy(MenuNumber[id]->Item[column][5], Item6);
#endif
    else
        MenuNumber[id]->Item[column][5][0] = 0;
    if (Item7)
#if defined(PLATFORM_LINUX)
        PortMenuLabel(MenuNumber[id]->Item[column][6], Item7);
#else
        strcpy(MenuNumber[id]->Item[column][6], Item7);
#endif
    else
        MenuNumber[id]->Item[column][6][0] = 0;
    if (Item8)
#if defined(PLATFORM_LINUX)
        PortMenuLabel(MenuNumber[id]->Item[column][7], Item8);
#else
        strcpy(MenuNumber[id]->Item[column][7], Item8);
#endif
    else
        MenuNumber[id]->Item[column][7][0] = 0;
    if (Item9)
#if defined(PLATFORM_LINUX)
        PortMenuLabel(MenuNumber[id]->Item[column][8], Item9);
#else
        strcpy(MenuNumber[id]->Item[column][8], Item9);
#endif
    else
        MenuNumber[id]->Item[column][8][0] = 0;
    if (Item10)
#if defined(PLATFORM_LINUX)
        PortMenuLabel(MenuNumber[id]->Item[column][9], Item10);
#else
        strcpy(MenuNumber[id]->Item[column][9], Item10);
#endif
    else
        MenuNumber[id]->Item[column][9][0] = 0;
    if (Item11)
#if defined(PLATFORM_LINUX)
        PortMenuLabel(MenuNumber[id]->Item[column][10], Item11);
#else
        strcpy(MenuNumber[id]->Item[column][10], Item11);
#endif
    else
        MenuNumber[id]->Item[column][10][0] = 0;
    if (Item12)
#if defined(PLATFORM_LINUX)
        PortMenuLabel(MenuNumber[id]->Item[column][11], Item12);
#else
        strcpy(MenuNumber[id]->Item[column][11], Item12);
#endif
    else
        MenuNumber[id]->Item[column][11][0] = 0;

    for (row_loop = 0; row_loop < MAX_MENU_ITEMS; row_loop++)
    {
        MenuNumber[id]->FirstNumberToInsert[column][row_loop] = -1;
        MenuNumber[id]->SecondNumberToInsert[column][row_loop] = -1;
    }

    if (column == 0)
    {
        uint8 temp_count = 0;
        MenuNumber[id]->TotalItemsInThisMenu = 0;
        for (uint8 c = 0; c < MAX_MENU_ITEMS; c++)
        {
            temp_count++;

            if (MenuNumber[id]->Item[0][c][0])
            {
                MenuNumber[id]->TotalItemsInThisMenu += temp_count;
                temp_count = 0;
            }
        }
    }
}

void CMenuSystem::SetColumnWidth(uint8 id, uint8 column, uint16 size)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id) || column >= MAX_MENU_COLUMNS) return;
#endif
    MenuNumber[id]->ColumnSize[column] = size;
}

void CMenuSystem::SetColumnOrientation(uint8 id, uint8 column, uint8 orientation)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id) || column >= MAX_MENU_COLUMNS) return;
#endif
    MenuNumber[id]->ItemOrientation[column] = orientation;
}

void CMenuSystem::SetHeaderOrientation(uint8 id, uint8 column, uint8 orientation)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id) || column >= MAX_MENU_COLUMNS) return;
#endif
    MenuNumber[id]->HeaderOrientation[column] = orientation;
}

void CMenuSystem::SetActiveMenuItem(uint8 id, int8 item)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id) || item < 0 || item >= MenuNumber[id]->TotalItemsInThisMenu) return;
#endif
    MenuNumber[id]->CurrentSelectedItem = item;
}

// Android's, with each colour test written the other way round
void CMenuSystem::FillGridWithCarColours(uint8 id)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id)) return;
#endif
    CRGBA TempCarCols[NUM_GRID_CAR_COLOURS];

    for (uint8 ca = 0; ca < NUM_GRID_CAR_COLOURS; ca++)
        TempCarCols[ca] = CRGBA(0, 0, 0, 255);

    uint8 colour_count = 0;
    uint8 num = 0;

    while (num < NUM_GRID_CAR_COLOURS)
    {
        RwRGBA col = CVehicleModelInfo::GetVehicleColour(colour_count);
        uint8 temp_col_num = colour_count;
        CRGBA temp_col(col.red, col.green, col.blue, 255);

        bool8 found = false;

        for (uint8 cc = 0; cc <= num; cc++)
        {
            if (num > 0)
            {
                if (temp_col.red > TempCarCols[cc].red - CAR_COLOUR_MATCH_RANGE && temp_col.green > TempCarCols[cc].green - CAR_COLOUR_MATCH_RANGE &&
                    temp_col.blue > TempCarCols[cc].blue - CAR_COLOUR_MATCH_RANGE && temp_col.red < TempCarCols[cc].red + CAR_COLOUR_MATCH_RANGE &&
                    temp_col.green < TempCarCols[cc].green + CAR_COLOUR_MATCH_RANGE && temp_col.blue < TempCarCols[cc].blue + CAR_COLOUR_MATCH_RANGE)
                    found = true;
            }
        }

        if (!found)
        {
            TempCarCols[num] = temp_col;
            MenuNumber[id]->CarColsNum[num] = temp_col_num;
            num++;
            colour_count = 0;
        }
        else
        {
            colour_count++;

            if (colour_count >= 128)
            {
                TempCarCols[num] = temp_col;
                MenuNumber[id]->CarColsNum[num] = temp_col_num;
                num++;
                colour_count = 0;
            }
        }
    }
}

uint8 CMenuSystem::GetCarColourFromGrid(uint8 id, uint8 col_id)
{
#if defined(PLATFORM_LINUX)
    if (!PortValidMenu(id) || col_id >= NUM_GRID_CAR_COLOURS) return 0;
#endif
    return MenuNumber[id]->CarColsNum[col_id];
}
