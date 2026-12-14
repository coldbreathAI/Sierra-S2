#include "text.h"
#include "messages.h"
#include "../Core/FileMgr.h"
#include "../Core/Game.h"
#include "../Core/KeyGen.h"
#include "../Core/Timer.h"
#include "../FrontEnd/Frontend.h"
#include <new>
#include <stdio.h>
#include <string.h>
// the original's file works out Camera.h and handlingMgr.h's constants at startup (8533a0-853440, #383)
#include "../Core/Camera.h"
#include "../Vehicles/handlingMgr.h"

// Android's, in its order
CText TheText;
char gGxtString[GXT_STRING_LENGTH];
char gGxtString2[GXT_STRING_LENGTH];
char GxtErrorString[GXT_ERROR_STRING_LENGTH];

// The numbers left bare in this file (#4452): the upper-case tables cover the characters 128 to 255 (hence `C - 128`),
// GxtCharToAscii's runs map the GXT font's accented letters back to Latin-1, and the Filename and CheckName buffers
// are sized for the GXT file names and a mission's 8-character table name; Android's text.cpp has the same literals

// libGTASA's order (DWARF: UpperCaseTable 521, FrenchUpperCaseTable 531), which the original's .data has too (8d3038,
// 8d30b8); Android's text has them the other way round
static unsigned char UpperCaseTable[128] = {
    128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149,
    150, 128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143, 144, 145, 146, 147, 148,
    149, 173, 173, 175, 176, 177, 178, 179, 180, 181, 182, 183, 184, 185, 186, 187, 188, 189, 190, 191, 192, 193,
    194, 195, 196, 197, 198, 199, 200, 201, 202, 203, 204, 205, 206, 207, 208, 209, 210, 211, 212, 213, 214, 215,
    216, 217, 218, 219, 220, 221, 222, 223, 224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237,
    238, 239, 240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, 252, 253, 254, 255,
};

static unsigned char FrenchUpperCaseTable[128] = {
    128, 129, 130, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140, 141, 142, 143, 144, 145, 146, 147, 148, 149,
    150, 65,  65,  65,  65,  132, 133, 69,  69,  69,  69,  73,  73,  73,  73,  79,  79,  79,  79,  85,  85,  85,
    85,  173, 173, 175, 176, 177, 178, 179, 180, 181, 182, 183, 184, 185, 186, 187, 188, 189, 190, 191, 192, 193,
    194, 195, 196, 197, 198, 199, 200, 201, 202, 203, 204, 205, 206, 207, 208, 209, 210, 211, 212, 213, 214, 215,
    216, 217, 218, 219, 220, 221, 222, 223, 224, 225, 226, 227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237,
    238, 239, 240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, 252, 253, 254, 255,
};

bool8 CKeyArray::Load(const UInt32 Bytes, s_native FileId, UInt32 *pNumCharsRead, bool8 LoadFromMemoryCard)
{
    // The disk entries are two little-endian 32-bit words even on ARM64.
    // Read batches, then widen their offsets. BinarySearch has signed 16-bit indices.
    UInt32 entries[128][2];
    if (LoadFromMemoryCard || Bytes % sizeof(entries[0]) || Bytes / sizeof(entries[0]) > 32767)
        return false;
    Count = Bytes / sizeof(entries[0]);
    pBuffer = new CKeyEntry[Count];
    for (UInt32 first = 0; first < Count;)
    {
        const UInt32 n = Count - first < 128 ? Count - first : 128;
        const Int32 size = n * sizeof(entries[0]);
        if (CFileMgr::Read(FileId, (char *)entries, size) != size)
        {
            Unload();
            return false;
        }
        for (UInt32 i = 0; i < n; ++i)
        {
            pBuffer[first + i].pData = (char *)(u_native)entries[i][0];
            pBuffer[first + i].TextHashKey = entries[i][1];
        }
        first += n;
        *pNumCharsRead += size;
    }
    return true;
}

void CKeyArray::Unload()
{
    if (pBuffer)
    {
        delete[] pBuffer;
        pBuffer = NULL;
    }

    Count = 0;
}

void CKeyArray::Update(char *pDataBuffer)
{
    UInt32 I = 0;

    CKeyEntry *p;
    for (p = pBuffer; I < Count; I++, p++)
    {
        p->pData = (char *)((u_native)p->pData + (u_native)pDataBuffer);
    }
}

char *CKeyArray::Search(const Char *pSearchKey, Bool8 *bFoundTheText)
{
    UInt32 hash_key = CKeyGen::GetUppercaseKey(pSearchKey);
    CKeyEntry *pFound = Count ? BinarySearch(hash_key, pBuffer, 0, Count - 1) : NULL;

    if (pFound == NULL)
    {
        *bFoundTheText = false;
        return NULL;
    }

    *bFoundTheText = true;
    return pFound->pData;
}

CKeyEntry *CKeyArray::BinarySearch(const UInt32 hash_key, CKeyEntry *pBuffer, Int16 StartIndex, Int16 EndIndex)
{
    UInt16 MiddleIndex;

    while (StartIndex <= EndIndex)
    {
        MiddleIndex = (StartIndex + EndIndex) / 2;

        if (pBuffer[MiddleIndex].TextHashKey == hash_key)
        {
            return &pBuffer[MiddleIndex];
        }
        else if (hash_key <= pBuffer[MiddleIndex].TextHashKey)
        {
            EndIndex = MiddleIndex - 1;
        }
        else
        {
            StartIndex = MiddleIndex + 1;
        }
    }

    return NULL;
}

bool8 CData::Load(const UInt32 Bytes, s_native FileId, UInt32 *pNumCharsRead, bool8 LoadFromMemoryCard)
{
    // Bound a damaged block before allocating. The standard GXT's largest
    // table is under 200 KiB, with room here for custom translations.
    if (LoadFromMemoryCard || Bytes > 16u * 1024 * 1024)
        return false;
    Count = Bytes;
    pBuffer = new char[Bytes];
    if (CFileMgr::Read(FileId, pBuffer, Count) != Count || (Bytes && pBuffer[Bytes - 1] != 0))
    {
        Unload();
        return false;
    }
    *pNumCharsRead += Bytes;
    return true;
}

void CData::Unload()
{
    if (pBuffer)
    {
        delete[] pBuffer;
        pBuffer = NULL;
    }

    Count = 0;
}

void CMissionTextOffsets::Load(const UInt32 Bytes, s_native FileId, UInt32 *pNumCharsRead, int32 ActualFileSize)
{
    NumberOfEntries = 0;
    if (!Bytes || Bytes > sizeof(OffsetEntries) || Bytes % sizeof(MissionTextOffset))
        return;
    if (CFileMgr::Read(FileId, (char *)OffsetEntries, Bytes) != (Int32)Bytes)
        return;
    *pNumCharsRead += Bytes;
    NumberOfEntries = Bytes / sizeof(MissionTextOffset);
}

char CText::GetUpperCase(const char C)
{
    switch (LanguageCode)
    {
    case 'e':
        if (C >= 'a' && C <= 'z')
            return C - ('a' - 'A');
        break;
    case 'f':
        if (C >= 'a' && C <= 'z')
            return C - ('a' - 'A');
        if (C >= 128 && C <= 255)
            return FrenchUpperCaseTable[C - 128];
        break;
    case 'g':
    case 'i':
    case 's':
        if (C >= 'a' && C <= 'z')
            return C - ('a' - 'A');
        if (C >= 128 && C <= 255)
            return UpperCaseTable[C - 128];
        break;
    }

    return C;
}

char *GxtCharToAscii(char *pInString, UInt8 amount_to_shift)
{
    char *pU = pInString;
    static char aStr[GXT_ASCII_STRING_LENGTH];
    Int32 I = 0;

    if (amount_to_shift > 0)
        pU += amount_to_shift;

    while (pU && I < GXT_ASCII_STRING_LENGTH - 1 && *pU != 0)
    {
        // the GXT font's accented letters (0x80-0xcf) back to their Latin-1 codes, a run at a time; '#' for the rest
        if (*pU >= 0x80)
        {
            if (*pU <= 0x83)
                aStr[I] = *pU + 0x40;
            else if (*pU >= 0x84 && *pU <= 0x8d)
                aStr[I] = *pU + 0x42;
            else if (*pU >= 0x8e && *pU <= 0x91)
                aStr[I] = *pU + 0x44;
            else if (*pU >= 0x92 && *pU <= 0x95)
                aStr[I] = *pU + 0x47;
            else if (*pU >= 0x96 && *pU <= 0x9a)
                aStr[I] = *pU + 0x49;
            else if (*pU >= 0x9b && *pU <= 0xa4)
                aStr[I] = *pU + 0x4b;
            else if (*pU >= 0xa5 && *pU <= 0xa8)
                aStr[I] = *pU + 0x4d;
            else if (*pU >= 0xa9 && *pU <= 0xcc)
                aStr[I] = *pU + 0x50;
            else if (*pU == 0xcd)
                aStr[I] = 0xd1;  // Ñ
            else if (*pU == 0xce)
                aStr[I] = 0xf1;  // ñ
            else if (*pU == 0xcf)
                aStr[I] = 0xbf;  // ¿
            else
                aStr[I] = '#';
        }
        else
            aStr[I] = *pU;

        pU++;
        I++;
    }

    aStr[I] = 0;
    return aStr;
}

char *GxtCharToAsciiForSaveLoad(char *pInString)
{
    char *pU = pInString;
    static char aStr[GXT_ASCII_STRING_LENGTH];
    Int32 I = 0;

    while (pU && I < GXT_ASCII_STRING_LENGTH - 1 && *pU != 0)
    {
        if (*pU >= 127 || *pU == '/' || *pU == '*' || *pU == '?')  // DEL and above, and what a file name can't hold
            aStr[I] = ' ';
        else
            aStr[I] = *pU;

        pU++;
        I++;
    }

    aStr[I] = 0;
    return aStr;
}

void TextCopy(char *pOutStr, const char *pInStr)
{
    while (*pInStr)
    {
        *pOutStr = *pInStr;
        pInStr++;
        pOutStr++;
    }

    *pOutStr = 0;
}

bool8 CText::ReadChunkHeader(ChunkHeader *pHead, s_native FileId, UInt32 *pNumCharsRead, bool8 LoadFromMemoryCard)
{
    if (LoadFromMemoryCard || CFileMgr::Read(FileId, (char *)pHead, sizeof(*pHead)) != sizeof(*pHead))
        return false;
    *pNumCharsRead += sizeof(*pHead);
    return true;
}

static const char *LanguageFile(int32 language)
{
    static const char *const files[] = {"AMERICAN.GXT", "FRENCH.GXT", "GERMAN.GXT", "ITALIAN.GXT", "SPANISH.GXT"};
    if (language < LANGUAGE_ENGLISH || language > LANGUAGE_SPANISH)
        language = LANGUAGE_ENGLISH;
    return files[language];
}

static bool ReadGxtDirectory(CText &owner, s_native file, CMissionTextOffsets &directory)
{
    UInt16 version[2];
    if (CFileMgr::Read(file, (char *)version, sizeof(version)) != sizeof(version) ||
        version[0] != 4 || version[1] != 8)
        return false;
    UInt32 bytes = sizeof(version);
    ChunkHeader head;
    if (!owner.ReadChunkHeader(&head, file, &bytes, false))
        return false;
    directory.NumberOfEntries = 0;
    if (!memcmp(head.Type, "TKEY", 4))
        return !CFileMgr::Seek(file, GXT_HEADER_SIZE, SEEK_SET); // single-table translation
    if (memcmp(head.Type, "TABL", 4))
        return false;
    directory.Load(head.Size, file, &bytes, GXT_MAIN_FILE_SIZE);
    return directory.NumberOfEntries != 0;
}

// Position at the requested table and bound it by the next physical offset,
// even when the directory is alphabetic. CFileMgr::Seek returns true on failure.
static bool PositionTextTable(s_native file, const CMissionTextOffsets &directory, const char *name,
                              bool mainTable, UInt32 &limit)
{
    limit = 0x7fffffffu;
    if (!directory.NumberOfEntries)
        return mainTable;
    UInt32 pos = 0;
    for (UInt16 i = 0; i < directory.NumberOfEntries; ++i)
    {
        const MissionTextOffset &entry = directory.OffsetEntries[i];
        if (!strncmp(entry.KeyStem, name, MISSION_TEXT_NAME_LENGTH))
        {
            pos = entry.Offset;
            break;
        }
    }
    if (pos < GXT_HEADER_SIZE + sizeof(ChunkHeader) + sizeof(MissionTextOffset) * directory.NumberOfEntries ||
        pos >= limit || CFileMgr::Seek(file, pos, SEEK_SET))
        return false;
    for (UInt16 i = 0; i < directory.NumberOfEntries; ++i)
    {
        const UInt32 next = directory.OffsetEntries[i].Offset;
        if (next > pos && next < limit)
            limit = next;
    }
    limit -= pos;
    if (!mainTable)
    {
        char actual[MISSION_TEXT_NAME_LENGTH];
        if (limit < sizeof(actual) || CFileMgr::Read(file, actual, sizeof(actual)) != sizeof(actual) ||
            strncmp(actual, name, sizeof(actual)))
            return false;
        limit -= sizeof(actual);
    }
    return true;
}

static bool ReadTextTable(CText &owner, s_native file, UInt32 limit, CKeyArray &keys, CData &data)
{
    UInt32 bytes = 0;
    ChunkHeader head;
    if (limit < 2 * sizeof(head) || !owner.ReadChunkHeader(&head, file, &bytes, false) ||
        memcmp(head.Type, "TKEY", 4) || head.Size > limit - 2 * sizeof(head) ||
        !keys.Load(head.Size, file, &bytes, false))
        return false;
    if (!owner.ReadChunkHeader(&head, file, &bytes, false) || memcmp(head.Type, "TDAT", 4) ||
        head.Size > limit - bytes || !data.Load(head.Size, file, &bytes, false))
        return false;
    for (UInt32 i = 0; i < keys.Count; ++i)
    {
        const CKeyEntry &entry = keys.pBuffer[i];
        const u_native offset = (u_native)entry.pData;
        if (offset >= (u_native)data.Count || (offset && data.pBuffer[offset - 1]) ||
            (i && entry.TextHashKey <= keys.pBuffer[i - 1].TextHashKey))
            return false;
    }
    keys.Update(data.pBuffer);
    return true;
}

static bool LoadMainText(CText &owner, int32 language, CMissionTextOffsets &directory,
                         CKeyArray &keys, CData &data)
{
    s_native file = CFileMgr::OpenFile(LanguageFile(language), "rb");
    if (!file)
        return false;
    UInt32 limit;
    const bool loaded = ReadGxtDirectory(owner, file, directory) &&
                        PositionTextTable(file, directory, "MAIN", true, limit) &&
                        ReadTextTable(owner, file, limit, keys, data);
    CFileMgr::CloseFile(file);
    if (!loaded)
    {
        keys.Unload();
        data.Unload();
        directory.NumberOfEntries = 0;
    }
    return loaded;
}

void CText::Load(bool8 bKeepMissionText)
{
    Unload(bKeepMissionText);
    bUsesMultipleTextChunks = false;
    MissionTextOffsets.NumberOfEntries = 0;
    LoadedCDErrorText[0] = 0;
    CFileMgr::SetDir("TEXT");
    if (FrontEndMenuManager.m_PrefsLanguage < LANGUAGE_ENGLISH ||
        FrontEndMenuManager.m_PrefsLanguage > LANGUAGE_SPANISH)
        FrontEndMenuManager.m_PrefsLanguage = LANGUAGE_ENGLISH;
    if (!LoadMainText(*this, FrontEndMenuManager.m_PrefsLanguage, MissionTextOffsets, KeyArray, Data))
    {
        if (FrontEndMenuManager.m_PrefsLanguage == LANGUAGE_ENGLISH ||
            !LoadMainText(*this, LANGUAGE_ENGLISH, MissionTextOffsets, KeyArray, Data))
        {
            CFileMgr::SetDir("");
            return;
        }
        FrontEndMenuManager.m_PrefsLanguage = LANGUAGE_ENGLISH;
    }
    CFileMgr::SetDir("");
    bUsesMultipleTextChunks = MissionTextOffsets.NumberOfEntries != 0;
    LanguageCode = "efgis"[FrontEndMenuManager.m_PrefsLanguage];
    strncpy(LoadedCDErrorText, GxtCharToAscii(Get("CDERROR"), 0), sizeof(LoadedCDErrorText) - 1);
    LoadedCDErrorText[sizeof(LoadedCDErrorText) - 1] = 0;
    bTextIsLoaded = true;

    // A malformed pack can pass the file-presence check. Do not retry
    // the same invalid file forever in the loading screen.
    if (!bKeepMissionText && CGame::bMissionPackGame && FrontEndMenuManager.CheckMissionPackValidMenu())
    {
        CTimer::Suspend();
        LoadMissionPackText();
        CFileMgr::SetDir("");
        CTimer::Resume();
    }
}

// A fix of PC's own bug (#4427, GTA_FIXES: the wiki's Fixes page). LoadMissionPackText and LoadMissionText keep the
// mission title's big-message rows (ClearAllMessagesDisplayedByGame(true)) and then free the mission text those
// messages may point into: a side mission's end message ("Taxi mission over", "Paramedic mission ended") is still up
// when the next one loads its text. CMessages::Display then reads the freed block every frame until the message's
// time is up, and InsertNumberInString and InsertPlayerControlKeysInString copy it, unbounded, into their 400-byte
// stack buffers. PC's heap mostly leaves the old text in place, so PC shows the old message to its end; a heap that
// reuses or scribbles on freed blocks (glibc with MALLOC_PERTURB_, ASan) overruns the stack. The kept messages are
// copied out of the block before it goes, so they show what PC shows, for as long
static char KeptBigMessageText[NUM_BIG_MESSAGE_ROWS][CMessages::MAX_NUM_BIG_MESSAGES][2][MAX_MESSAGE_LENGTH];

static void CopyBigMessagesOutOfMissionText(char *pMissionText, Int32 MissionTextSize)
{
    for (Int32 Row = 0; Row < NUM_BIG_MESSAGE_ROWS; Row++)
    {
        for (Int32 Slot = 0; Slot < CMessages::MAX_NUM_BIG_MESSAGES; Slot++)
        {
            CQueuedMessage &Message = CMessages::BIGMessages[Row][Slot];
            char **ppText[2] = {&Message.pMessage, &Message.pShortMessage};

            for (Int32 Which = 0; Which < 2; Which++)
            {
                char *pText = *ppText[Which];
                if (pText != NULL && pMissionText != NULL && pText >= pMissionText &&
                    pText < pMissionText + MissionTextSize)
                {
                    CMessages::GxtStringCopy(KeptBigMessageText[Row][Slot][Which], pText, MAX_MESSAGE_LENGTH);
                    *ppText[Which] = KeptBigMessageText[Row][Slot][Which];
                }
            }
        }
    }
}

void CText::LoadMissionPackText()
{
    CMessages::ClearAllMessagesDisplayedByGame(true);
    CopyBigMessagesOutOfMissionText(MissionTextData.pBuffer, MissionTextData.Count);
    MissionTextKeyArray.Unload();
    MissionTextData.Unload();
    bMissionTextIsLoaded = false;
    memset(LoadedMissionTextName, 0, sizeof(LoadedMissionTextName));

    CFileMgr::SetDirMyDocuments();
    Char filename[50];
    sprintf(filename, "MPACK//MPACK%d//TEXT.GXT", CGame::bMissionPackGame);
    s_native file = CFileMgr::OpenFile(filename, "rb");
    if (!file)
        return;

    CMissionTextOffsets directory;
    UInt32 limit;
    bMissionTextIsLoaded = ReadGxtDirectory(*this, file, directory) &&
                           PositionTextTable(file, directory, "MAIN", true, limit) &&
                           ReadTextTable(*this, file, limit, MissionTextKeyArray, MissionTextData);
    CFileMgr::CloseFile(file);
    if (bMissionTextIsLoaded)
        strcpy(LoadedMissionTextName, "MPNAME");
    else
    {
        MissionTextKeyArray.Unload();
        MissionTextData.Unload();
    }
}

void CText::GetNameOfLoadedMissionText(char *pStringToFill)
{
    strcpy(pStringToFill, LoadedMissionTextName);
}

#if defined(__SWITCH2__) || defined(SIERRA_SPANISH)
// Standalone cues missing from the Spanish PC tables. Several also appear
// as part of longer, already-localised lines. OTB's other missing key is a
// racehorse name, kept as supplied just like the adjacent proper names.
// Match the English source as well as the table and key, so custom scripts
// reusing a key keep their own wording. All text here uses 8-bit GXT glyphs:
// ^ is inverted exclamation, af inverted question and 98/9e/a6 accented a/e/o.
static const char *SpanishCue(const char *mission, const CKeyEntry &entry)
{
    static const struct Cue
    {
        const char *mission;
        UInt32 key;
        UInt32 sourceCrc;
        const char *text;
    } cues[] = {
        {"CAT",    0x9177a36au, 0xc4dfb2b1u, "~z~Pero me est\x98s partiendo el coraz\xa6n..."},
        {"CRASH1", 0xbf92db43u, 0x1437427du, "Brrrum... Brrrum... (se derrumba el edificio)"},
        {"DSERT4", 0x647a32a3u, 0xb8cbacf3u, "~z~No le des vueltas."},
        {"LAFIN1", 0x02b40aafu, 0xf35313b4u, "~z~\xafY a ti c\xa6mo te va, Smoke?"},
        {"RIOT4",  0x0bb5da77u, 0x795a0bd0u, "~z~no hace falta que le pegues un tiro."},
        {"RIOT4",  0xe2d67f42u, 0xba911425u, "~z~Eso es todo."},
        {"RYDER3", 0x7f439b5au, 0x262469feu, "~z~^Uf! Qu\x9e fuerte."},
        {"STRAP4", 0x95890709u, 0xf712b6cbu, "~z~Venga."},
        {"SWEET6", 0xca9b0155u, 0x4aef1decu, "~z~^Eh, chica!"},
        {"SWEET6", 0xd72b7cf5u, 0x1379a85eu, "~z~^Carl! \xafQu\x9e te pasa?"}
    };
    for (UInt32 i = 0; i < sizeof(cues) / sizeof(cues[0]); ++i)
    {
        if (entry.TextHashKey == cues[i].key && !strcmp(mission, cues[i].mission) &&
            CKeyGen::GetKey(entry.pData) == cues[i].sourceCrc)
            return cues[i].text;
    }
    return NULL;
}

// Merge only absent/empty keys, once at a mission change. Both input arrays
// are sorted. Leave the live search path untouched and keep one owned TDAT
// allocation so queued messages survive unload via CopyBigMessagesOutOfMissionText.
static void AddMissingMissionKeys(const char *mission, CKeyArray &keys, CData &data,
                                  const CKeyArray &english, const CData &fallback)
{
    UInt32 i = 0;
    UInt32 total = keys.Count;
    UInt32 englishBytes = 0;
    UInt32 cueBytes = 0;
    for (UInt32 j = 0; j < english.Count; ++j)
    {
        const CKeyEntry &candidate = english.pBuffer[j];
        while (i < keys.Count && keys.pBuffer[i].TextHashKey < candidate.TextHashKey)
            ++i;
        if (i == keys.Count || keys.pBuffer[i].TextHashKey != candidate.TextHashKey)
            ++total;
        else if (*keys.pBuffer[i].pData || !*candidate.pData)
            continue;
        const char *cue = SpanishCue(mission, candidate);
        if (cue)
            cueBytes += strlen(cue) + 1;
        else
            englishBytes = fallback.Count;
    }
    if ((!englishBytes && !cueBytes) || total > 32767)
        return;

    // Preserve shared string offsets. Only keep English data if there is
    // an untranslated key. Each custom cue fits once (unique key per table).
    const Int32 bytes = data.Count + englishBytes + cueBytes;
    char *combined = new char[bytes];
    if (data.Count)
        memcpy(combined, data.pBuffer, data.Count);
    if (englishBytes)
        memcpy(combined + data.Count, fallback.pBuffer, englishBytes);
    char *nextCue = combined + data.Count + englishBytes;
    CKeyEntry *merged = new CKeyEntry[total];
    i = 0;
    UInt32 j = 0;
    for (UInt32 k = 0; k < total; ++k)
    {
        CKeyEntry *es = i < keys.Count ? keys.pBuffer + i : NULL;
        const CKeyEntry *en = j < english.Count ? english.pBuffer + j : NULL;
        const bool same = es && en && es->TextHashKey == en->TextHashKey;
        if (es && (!en || es->TextHashKey < en->TextHashKey || (same && (*es->pData || !*en->pData))))
        {
            merged[k].TextHashKey = es->TextHashKey;
            merged[k].pData = combined + (es->pData - data.pBuffer);
            ++i;
            if (same)
                ++j;
        }
        else
        {
            merged[k].TextHashKey = en->TextHashKey;
            const char *cue = SpanishCue(mission, *en);
            if (cue)
            {
                const size_t size = strlen(cue) + 1;
                memcpy(nextCue, cue, size);
                merged[k].pData = nextCue;
                nextCue += size;
            }
            else
                merged[k].pData = combined + data.Count + (en->pData - fallback.pBuffer);
            ++j;
            if (same)
                ++i;
        }
    }
    keys.Unload();
    keys.pBuffer = merged;
    keys.Count = total;
    data.Unload();
    data.pBuffer = combined;
    data.Count = bytes;
}
#endif

void CText::LoadMissionText(char *pMissionTextStem)
{
    if (CGame::bMissionPackGame)
        return;

    CMessages::ClearAllMessagesDisplayedByGame(true);
    CopyBigMessagesOutOfMissionText(MissionTextData.pBuffer, MissionTextData.Count);
    MissionTextKeyArray.Unload();
    MissionTextData.Unload();
    bMissionTextIsLoaded = false;
    memset(LoadedMissionTextName, 0, sizeof(LoadedMissionTextName));

    if (!pMissionTextStem || !*pMissionTextStem || !bUsesMultipleTextChunks)
        return;
    UInt16 length = 0;
    while (length < sizeof(LoadedMissionTextName) && pMissionTextStem[length])
        ++length;
    if (length == sizeof(LoadedMissionTextName))
        return;

    CTimer::Suspend();
    CFileMgr::SetDir("TEXT");
    const int32 language = FrontEndMenuManager.m_PrefsLanguage;
    s_native file = CFileMgr::OpenFile(LanguageFile(language), "rb");
    UInt32 limit;
    if (file)
    {
        bMissionTextIsLoaded = PositionTextTable(file, MissionTextOffsets, pMissionTextStem, false, limit) &&
                               ReadTextTable(*this, file, limit, MissionTextKeyArray, MissionTextData);
        CFileMgr::CloseFile(file);
    }
    if (!bMissionTextIsLoaded)
    {
        MissionTextKeyArray.Unload();
        MissionTextData.Unload();
    }

#if defined(__SWITCH2__) || defined(SIERRA_SPANISH)
    // Only the active mission can supply fallback keys. Never consult another
    // mission, a mission pack, or a stale translation after a language change.
    if (language == LANGUAGE_SPANISH)
    {
        file = CFileMgr::OpenFile(LanguageFile(LANGUAGE_ENGLISH), "rb");
        if (file)
        {
            CMissionTextOffsets directory;
            CKeyArray englishKeys;
            CData englishData;
            if (ReadGxtDirectory(*this, file, directory) &&
                PositionTextTable(file, directory, pMissionTextStem, false, limit) &&
                ReadTextTable(*this, file, limit, englishKeys, englishData))
            {
                AddMissingMissionKeys(pMissionTextStem, MissionTextKeyArray, MissionTextData, englishKeys, englishData);
                bMissionTextIsLoaded = true;
            }
            CFileMgr::CloseFile(file);
        }
    }
#endif
    CFileMgr::SetDir("");
    CTimer::Resume();
    if (bMissionTextIsLoaded)
        memcpy(LoadedMissionTextName, pMissionTextStem, length);
}

void CText::Unload(bool8 bKeepMissionText)
{
    UInt16 loop;
    CMessages::ClearAllMessagesDisplayedByGame(false);

    KeyArray.Unload();
    Data.Unload();

    bTextIsLoaded = false;

    if (!bKeepMissionText)
    {
        MissionTextKeyArray.Unload();
        MissionTextData.Unload();

        bMissionTextIsLoaded = false;
        for (loop = 0; loop < MISSION_TEXT_NAME_LENGTH; loop++)
            LoadedMissionTextName[loop] = 0;
    }
}

char *CText::Get(const char *Ident)
{
    char *pReturnText;
    Bool8 Found = false;

    if (Ident[0] == ' ' || Ident[0] == 0)
    {
        GxtErrorString[0] = 0;
        return GxtErrorString;
    }

    pReturnText = KeyArray.Search(Ident, &Found);

    if (Found)
        return pReturnText;

    if ((CGame::bMissionPackGame && bMissionTextIsLoaded) || (bUsesMultipleTextChunks && bMissionTextIsLoaded))
    {
        pReturnText = MissionTextKeyArray.Search(Ident, &Found);
        if (Found)
            return pReturnText;
    }

    GxtErrorString[0] = 0;
    return GxtErrorString;
}

CText::CText()
{
    bTextIsLoaded = false;
    bMissionTextIsLoaded = false;
    bUsesMultipleTextChunks = false;
    LanguageCode = 'e';
    for (UInt16 loop = 0; loop < MISSION_TEXT_NAME_LENGTH; loop++)
        LoadedMissionTextName[loop] = 0;

    for (Int32 i = 0; i < GXT_ERROR_STRING_LENGTH; i++)
        GxtErrorString[i] = 0;
}

CText::~CText()
{
}
