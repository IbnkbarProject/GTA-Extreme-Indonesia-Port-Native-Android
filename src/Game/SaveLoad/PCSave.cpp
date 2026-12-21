#include "pcsave.h"
#include "GenericGameStorage.h"
#include "../Core/FileMgr.h"
#include "../Renderer/font.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include <stdio.h>
#include <string.h>
// the original's file works out Camera.h and handlingMgr.h's constants at startup (851c30-851cd0, #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

// InitUserDirectories, not in Android: PC calls it where Android calls CFileMgr::SetDirMyDocuments
#include "../win/osw.h"
#if defined(PLATFORM_LINUX)
#include "../../../port/linux/platform/save_transaction.h"
#endif

C_PcSave PcSaveHelper;
// in .bss here, where Android initialises it to "GTASAsf"
char DefaultPCSaveFileName[MAX_PATH];
char TopLineEmptyFile[27] = "THIS FILE IS NOT VALID YET";

void C_PcSave::SetSaveDirectory(const char *pDirName)
{
    sprintf(DefaultPCSaveFileName, "%s\\%s", pDirName, "GTASAsf");
#if defined(GTA_PORT)
    fprintf(stderr, "save: save directory '%s'\n", DefaultPCSaveFileName);
#endif
}

Int8 C_PcSave::SaveSlot(int8 SlotNum)
{
    CGenericGameStorage::MakeValidSaveName(SlotNum);
    PcSaveHelper.ErrorCode = NO_ERR_SUCCESS;
    InitUserDirectories();
    CGenericGameStorage::DoGameSpecificStuffBeforeSave();

    if (CGenericGameStorage::GenericSave(0))
        return NO_ERR_SUCCESS;

    return SAVE_NOT_SUCCESS_WRITE_ERR;
}

void C_PcSave::GenerateGameFilename(int SlotIndex, char *pString)
{
    sprintf(pString, "%s%i%s", DefaultPCSaveFileName, SlotIndex + 1, ".b");
}

bool C_PcSave::DeleteSlot(int8 SlotNumber)
{
    PcSaveHelper.ErrorCode = NO_ERR_SUCCESS;

    char FileToUse[MAX_PATH];
    s_native FileHandle = 0;
    int AmountWritten = 0;  // AmountWritten, AmountToGo unused: libGTASA's DWARF (452 const 0, 453 const 300000)
    int AmountToGo = 300000;

    sprintf(FileToUse, "%s%i.b", DefaultPCSaveFileName, SlotNumber + 1);

    DeleteFileA(FileToUse);

    FileHandle = CFileMgr::OpenFile(FileToUse, "rb");
    if (FileHandle)
    {
        CFileMgr::CloseFile(FileHandle);
        return false;
    }

    return true;
}

// the file's out-of-line copies of GetSlotPC (619020) and GetSlotFileNamePC (619030) show it used them, but not where:
// they're used here for every ms_Slots write and ms_SlotFileName access, which compile the same as the arrays.
// GetSlotPC is libGTASA's (GenericGameStorage.h:202, returning int32 *), which Android's text never calls
void C_PcSave::PopulateSlotInfo()
{
    char FileToOpen[MAX_PATH];
    char SaveDateTime[SAVE_SLOT_DATE_LENGTH];
    int SlotIndex;
    s_native FileHandle = 0;
    char *MonthName = NULL;
    bool FileDataNotCorrupt = true;  // unused: libGTASA's DWARF (202, const 1)
    char *TempCorruptedMessage;  // the original's DWARF names it and declares it here
    CSimpleVariablesSaveStructure slotData;

    PcSaveHelper.ErrorCode = NO_ERR_SUCCESS;

    for (SlotIndex = 0; SlotIndex < NUM_SAVE_SLOTS; SlotIndex++)
    {
        *CGenericGameStorage::GetSlotPC(SlotIndex) = SLOT_FREE;
        CGenericGameStorage::GetSlotFileNamePC(SlotIndex)[0] = 0;
        CGenericGameStorage::ms_SlotSaveDate[SlotIndex][0] = 0;
    }

    for (SlotIndex = 0; SlotIndex < NUM_SAVE_SLOTS; SlotIndex++)
    {
        GenerateGameFilename(SlotIndex, FileToOpen);
#if defined(PLATFORM_LINUX)
        PortSaveTxnRecoverSlot(FileToOpen);
#endif

        FileHandle = CFileMgr::OpenFile(FileToOpen, "rb");
#if defined(PLATFORM_LINUX)
        // v1.1.0 (55) P02: a slot's line only when what it holds changes: the menu scans the slots each time it is
        // drawn (v54's 5033D log: 383 lines, 48 scans of the same eight)
        {
            static signed char lastSlotState[NUM_SAVE_SLOTS];  // 0: not seen, 1: opened, 2: missing
            const signed char slotState = FileHandle ? 1 : 2;
            if (lastSlotState[SlotIndex] != slotState)
            {
                lastSlotState[SlotIndex] = slotState;
                fprintf(stderr, "slot %d: '%s' %s\n", SlotIndex, FileToOpen, FileHandle ? "opened" : "missing");
            }
        }
#elif defined(GTA_PORT)
        fprintf(stderr, "slot %d: '%s' %s\n", SlotIndex, FileToOpen, FileHandle ? "opened" : "missing");
#endif

#if defined(PLATFORM_LINUX)
        memset(&slotData, 0, sizeof(slotData));
        MonthName = NULL;

        if (FileHandle)
        {
            char blockTag[SAVE_BLOCK_TAG_LENGTH];
            memset(blockTag, 0, sizeof(blockTag));
            const int tagRead = CFileMgr::Read(FileHandle, blockTag, SAVE_BLOCK_TAG_LENGTH);
            const bool tagOk = (tagRead == SAVE_BLOCK_TAG_LENGTH && memcmp(blockTag, "BLOCK", SAVE_BLOCK_TAG_LENGTH) == 0);
            const int dataRead = tagOk ? CFileMgr::Read(FileHandle, (char *)&slotData, sizeof(slotData)) : 0;
            const bool metaOk = (tagOk && dataRead == (int)sizeof(slotData));
            CFileMgr::CloseFile(FileHandle);
            FileHandle = 0;

            if (metaOk)
            {
                slotData.m_MissionName[sizeof(slotData.m_MissionName) - 1] = 0;
                if (strncmp((char *)slotData.m_MissionName, TopLineEmptyFile, sizeof(TopLineEmptyFile) - 1) != 0)
                {
                    *CGenericGameStorage::GetSlotPC(SlotIndex) = SLOT_FILLED;
                    gtaind_save::CopySanitizedMissionName(CGenericGameStorage::GetSlotFileNamePC(SlotIndex),
                                                          SAVE_MISSION_NAME_LENGTH + 1,
                                                          (const unsigned char *)slotData.m_MissionName,
                                                          SAVE_MISSION_NAME_LENGTH);
                }
                else
                {
                    fprintf(stderr, "slot %d: empty-file name '%.24s'\n", SlotIndex, (char *)slotData.m_MissionName);
                }
            }
            else
            {
                *CGenericGameStorage::GetSlotPC(SlotIndex) = SLOT_FILLED;
                CGenericGameStorage::GetSlotFileNamePC(SlotIndex)[0] = 0;
            }
        }

        if (CGenericGameStorage::GetSlot(SlotIndex) == SLOT_FILLED)
        {
            if (!CGenericGameStorage::CheckDataNotCorrupt(SlotIndex, FileToOpen))
            {
                fprintf(stderr, "slot %d: corrupt (checksum or version)\n", SlotIndex);
                TempCorruptedMessage = TheText.Get("FEC_SLC");
                CMessages::InsertNumberInString(TempCorruptedMessage, SlotIndex + 1, -1, -1, -1, -1, -1,
                                                CGenericGameStorage::GetSlotFileNamePC(SlotIndex));
                CGenericGameStorage::ms_SlotSaveDate[SlotIndex][0] = 0;
            }
            else
            {
                SYSTEMTIME SaveTime = slotData.m_SaveTime;
                MonthName = NULL;
                if (gtaind_save::IsValidPcSaveMonth(SaveTime.wMonth))
                {
                    static const char *const kMonthKeys[12] = {
                        "MONTH1", "MONTH2", "MONTH3", "MONTH4", "MONTH5", "MONTH6",
                        "MONTH7", "MONTH8", "MONTH9", "MONTH10", "MONTH11", "MONTH12"
                    };
                    char *gxtMonth = TheText.Get(kMonthKeys[SaveTime.wMonth - 1]);
                    if (gxtMonth)
                        MonthName = GxtCharToAsciiForSaveLoad(gxtMonth);
                }
                gtaind_save::FormatSafePcSaveDateTime(SaveDateTime, sizeof(SaveDateTime), SaveTime.wDay, MonthName,
                                                      SaveTime.wYear, SaveTime.wHour, SaveTime.wMinute,
                                                      SaveTime.wSecond);
                AsciiToGxtChar(SaveDateTime, CGenericGameStorage::ms_SlotSaveDate[SlotIndex]);
            }
        }
#else
        if (FileHandle)
        {
            // past the first block's tag ("BLOCK")
            CFileMgr::Seek(FileHandle, SAVE_BLOCK_TAG_LENGTH, 0);
            CFileMgr::Read(FileHandle, (char *)&slotData, sizeof(slotData));
            if (strncmp((char *)slotData.m_MissionName, TopLineEmptyFile, sizeof(TopLineEmptyFile) - 1) != 0)
            {
                *CGenericGameStorage::GetSlotPC(SlotIndex) = SLOT_FILLED;
                memcpy(CGenericGameStorage::GetSlotFileNamePC(SlotIndex), slotData.m_MissionName,
                       SAVE_MISSION_NAME_LENGTH * sizeof(GxtChar));
                CGenericGameStorage::GetSlotFileNamePC(SlotIndex)[SAVE_MISSION_NAME_LENGTH] = 0;
            }
#if defined(GTA_PORT)
            else
                fprintf(stderr, "slot %d: empty-file name '%.24s'\n", SlotIndex, (char *)slotData.m_MissionName);
#endif
            CFileMgr::CloseFile(FileHandle);
        }

        if (CGenericGameStorage::GetSlot(SlotIndex) == SLOT_FILLED)
        {
            if (!CGenericGameStorage::CheckDataNotCorrupt(SlotIndex, FileToOpen))
            {
#if defined(GTA_PORT)
                fprintf(stderr, "slot %d: corrupt (checksum or version)\n", SlotIndex);
#endif
                // Android's text nests the Get call as the first argument, but the DWARF has this variable: cl evaluates
                // arguments right to left, and the original calls Get before any push
                TempCorruptedMessage = TheText.Get("FEC_SLC");
                CMessages::InsertNumberInString(TempCorruptedMessage, SlotIndex + 1, -1, -1, -1, -1, -1,
                                                CGenericGameStorage::GetSlotFileNamePC(SlotIndex));
            }
            else
            {
                // the original's own copy: it copies the 16-byte SYSTEMTIME into a frame slot of its own before the
                // switch (reading slotData's in place is 287 bytes off). PC-only code: the DWARF's body is Android's
                SYSTEMTIME SaveTime = slotData.m_SaveTime;
                switch (SaveTime.wMonth)
                {
                case 1:
                    MonthName = GxtCharToAsciiForSaveLoad(TheText.Get("MONTH1"));
                    break;
                case 2:
                    MonthName = GxtCharToAsciiForSaveLoad(TheText.Get("MONTH2"));
                    break;
                case 3:
                    MonthName = GxtCharToAsciiForSaveLoad(TheText.Get("MONTH3"));
                    break;
                case 4:
                    MonthName = GxtCharToAsciiForSaveLoad(TheText.Get("MONTH4"));
                    break;
                case 5:
                    MonthName = GxtCharToAsciiForSaveLoad(TheText.Get("MONTH5"));
                    break;
                case 6:
                    MonthName = GxtCharToAsciiForSaveLoad(TheText.Get("MONTH6"));
                    break;
                case 7:
                    MonthName = GxtCharToAsciiForSaveLoad(TheText.Get("MONTH7"));
                    break;
                case 8:
                    MonthName = GxtCharToAsciiForSaveLoad(TheText.Get("MONTH8"));
                    break;
                case 9:
                    MonthName = GxtCharToAsciiForSaveLoad(TheText.Get("MONTH9"));
                    break;
                case 10:
                    MonthName = GxtCharToAsciiForSaveLoad(TheText.Get("MONTH10"));
                    break;
                case 11:
                    MonthName = GxtCharToAsciiForSaveLoad(TheText.Get("MONTH11"));
                    break;
                case 12:
                    MonthName = GxtCharToAsciiForSaveLoad(TheText.Get("MONTH12"));
                    break;
                }
                sprintf(SaveDateTime, "%02d %s %04d %02d:%02d:%02d", SaveTime.wDay, MonthName, SaveTime.wYear,
                        SaveTime.wHour, SaveTime.wMinute, SaveTime.wSecond);
                AsciiToGxtChar(SaveDateTime, CGenericGameStorage::ms_SlotSaveDate[SlotIndex]);
            }
        }
#endif
    }
}
