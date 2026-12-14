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

C_PcSave PcSaveHelper;
// in .bss here, where Android initialises it to "GTASAsf"
char DefaultPCSaveFileName[MAX_PATH];
char TopLineEmptyFile[27] = "THIS FILE IS NOT VALID YET";

// The numbers left bare in this file (#4452) are Android's literals too: TopLineEmptyFile's size (its text and NUL),
// DeleteSlot's unused 300000 (the DWARF's constant) and the months 1 to 12 of the save's date, each with its MONTHn key

void C_PcSave::SetSaveDirectory(const char *pDirName)
{
    // A clipped prefix could point two slots at the same file. Leave room
    // for the slot suffix as well as the temporary and recovery extensions.
    const int n = pDirName && *pDirName
        ? snprintf(DefaultPCSaveFileName, sizeof(DefaultPCSaveFileName), "%s\\GTASAsf", pDirName)
        : -1;
    if (n < 0 || n + sizeof("8.b.tmp") > sizeof(DefaultPCSaveFileName))
        DefaultPCSaveFileName[0] = 0;
}

#ifdef __SWITCH__
extern "C" void PortSwitchLog(const char *format, ...);
#endif

Int8 C_PcSave::SaveSlot(int8 SlotNum)
{
#ifdef __SWITCH__
    PortSwitchLog("[Save] SaveSlot(%d) started", (int)(SlotNum + 1));
#endif
    CGenericGameStorage::MakeValidSaveName(SlotNum);
    if (!CGenericGameStorage::ms_ValidSaveName[0])
    {
        PcSaveHelper.ErrorCode = SAVE_NOT_SUCCESS_OPEN_ERR;
        return SAVE_NOT_SUCCESS_OPEN_ERR;
    }
    PcSaveHelper.ErrorCode = NO_ERR_SUCCESS;
    InitUserDirectories();
    CGenericGameStorage::DoGameSpecificStuffBeforeSave();

    if (CGenericGameStorage::GenericSave(0))
    {
#ifdef __SWITCH__
        PortSwitchLog("[Save] SaveSlot(%d) succeeded", (int)(SlotNum + 1));
#endif
        return NO_ERR_SUCCESS;
    }

#ifdef __SWITCH__
    PortSwitchLog("[Save] SaveSlot(%d) FAILED (ErrorCode=%d)", (int)(SlotNum + 1), (int)PcSaveHelper.ErrorCode);
#endif
    return SAVE_NOT_SUCCESS_WRITE_ERR;
}

void C_PcSave::GenerateGameFilename(int SlotIndex, char *pString)
{
    // All callers provide a MAX_PATH buffer. Never use a truncated path.
    const int n = SlotIndex >= 0 && SlotIndex < NUM_SAVE_SLOTS && DefaultPCSaveFileName[0]
        ? snprintf(pString, MAX_PATH, "%s%i.b", DefaultPCSaveFileName, SlotIndex + 1)
        : -1;
    if (n < 0 || n >= MAX_PATH)
        pString[0] = 0;
}

bool C_PcSave::DeleteSlot(int8 SlotNumber)
{
    PcSaveHelper.ErrorCode = NO_ERR_SUCCESS;

    char FileToUse[MAX_PATH];
    s_native FileHandle = 0;
    int AmountWritten = 0;  // AmountWritten, AmountToGo unused: libGTASA's DWARF (452 const 0, 453 const 300000)
    int AmountToGo = 300000;

    GenerateGameFilename(SlotNumber, FileToUse);
    if (!FileToUse[0])
    {
        PcSaveHelper.ErrorCode = DELETE_NOT_SUCCESS_OPEN_ERR;
        return false;
    }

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
        if (!FileToOpen[0])
            continue;

        FileHandle = CFileMgr::OpenFile(FileToOpen, "rb");

        if (FileHandle)
        {
            // past the first block's tag ("BLOCK")
            CFileMgr::Seek(FileHandle, SAVE_BLOCK_TAG_LENGTH, 0);
            // (fix) PC took slotData as read even when the file was shorter (an empty file from a save on a full
            // disk): its mission name and date were whatever the stack held. A short file's are empty, so the slot is
            // listed, and CheckDataNotCorrupt below marks it corrupted
            if (CFileMgr::Read(FileHandle, (char *)&slotData, sizeof(slotData)) != (int32)sizeof(slotData))
                memset(&slotData, 0, sizeof(slotData));
            if (strncmp((char *)slotData.m_MissionName, TopLineEmptyFile, sizeof(TopLineEmptyFile) - 1) != 0)
            {
                *CGenericGameStorage::GetSlotPC(SlotIndex) = SLOT_FILLED;
                memcpy(CGenericGameStorage::GetSlotFileNamePC(SlotIndex), slotData.m_MissionName,
                       SAVE_MISSION_NAME_LENGTH * sizeof(GxtChar));
                CGenericGameStorage::GetSlotFileNamePC(SlotIndex)[SAVE_MISSION_NAME_LENGTH] = 0;
            }
            CFileMgr::CloseFile(FileHandle);
        }

        if (CGenericGameStorage::GetSlot(SlotIndex) == SLOT_FILLED)
        {
            if (!CGenericGameStorage::CheckDataNotCorrupt(SlotIndex, FileToOpen))
            {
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
    }
}
