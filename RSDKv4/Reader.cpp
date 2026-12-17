#include "RetroEngine.hpp"
#include <string>

RSDKContainer rsdkContainer;
static bool usingV3DataFolder = false;

bool IsUsingRSDKv3Data()
{
    if (usingV3DataFolder)
        return true;

    for (int pack = 0; pack < rsdkContainer.packCount; ++pack) {
        if (rsdkContainer.packFormats[pack] == RSDK_PACK_FORMAT_V3)
            return true;
    }
    return false;
}

#if RETRO_VANILLA_LIKE
char fileName[0x100];
#else
char fileName[0x500];
#endif
byte fileBuffer[0x2000];
int fileSize          = 0;
int vFileSize         = 0;
int readPos           = 0;
int readSize          = 0;
int bufferPosition    = 0;
int virtualFileOffset = 0;
bool useEncryption    = false;
byte packID           = 0;
byte eStringPosA;
byte eStringPosB;
byte eStringNo;
byte eNybbleSwap;
bool useV3Encryption = false;
byte encryptionStringA[0x10];
byte encryptionStringB[0x10];

FileIO *cFileHandle = nullptr;

static const byte v3EncryptionStringA[] = "4RaS9D7KaEbxcp2o5r6t";
static const byte v3EncryptionStringB[] = "3tRaUxLmEaSn";

static void AdvanceV3EncryptionState()
{
    ++eStringPosA;
    ++eStringPosB;
    if (eStringPosA <= 19 || eStringPosB <= 11) {
        if (eStringPosA > 19) {
            eStringPosA = 1;
            eNybbleSwap ^= 1;
        }
        if (eStringPosB > 11) {
            eStringPosB = 1;
            eNybbleSwap ^= 1;
        }
    }
    else {
        eStringNo = (eStringNo + 1) & 0x7F;
        if (eNybbleSwap) {
            eNybbleSwap = 0;
            eStringPosA = (eStringNo % 12) + 6;
            eStringPosB = (eStringNo % 5) + 4;
        }
        else {
            eNybbleSwap = 1;
            eStringPosA = (eStringNo % 15) + 3;
            eStringPosB = (eStringNo % 7) + 1;
        }
    }
}

static void InitializeV3Encryption(int size)
{
    eStringNo = (size & 0x1FC) >> 2;
    eStringPosB = (eStringNo % 9) + 1;
    eStringPosA = (eStringNo % eStringPosB) + 1;
    eNybbleSwap = 0;
}

static byte DecryptV3Byte(byte value)
{
    value ^= v3EncryptionStringB[eStringPosB] ^ eStringNo;
    if (eNybbleSwap)
        value = ((value & 0x0F) << 4) | (value >> 4);
    value ^= v3EncryptionStringA[eStringPosA];
    AdvanceV3EncryptionState();
    return value;
}

static std::string NormalizePackPath(const char *path)
{
    std::string normalized(path);
    for (char &character : normalized) {
        if (character == '\\')
            character = '/';
        character = (char)tolower((unsigned char)character);
    }
    return normalized;
}

static bool ReadV3ArchiveFiles(FileIO *archive, int archiveSize, byte archiveID, std::vector<RSDKV3FileInfo> &files)
{
    byte value[4];
    if (fSeek(archive, 0, SEEK_SET) < 0 || fRead(value, 1, 4, archive) != 4)
        return false;

    uint headerSize = (uint)value[0] | ((uint)value[1] << 8) | ((uint)value[2] << 16) | ((uint)value[3] << 24);
    if (fRead(value, 1, 2, archive) != 2)
        return false;
    uint directoryCount = (uint)value[0] | ((uint)value[1] << 8);
    if (headerSize < 6 || headerSize > (uint)archiveSize || !directoryCount)
        return false;

    struct DirectoryInfo {
        std::string path;
        uint offset;
    };
    std::vector<DirectoryInfo> directories;
    directories.reserve(directoryCount);

    for (uint i = 0; i < directoryCount; ++i) {
        byte nameLength = 0;
        if (fRead(&nameLength, 1, 1, archive) != 1 || !nameLength)
            return false;

        char name[0x100];
        if (fRead(name, 1, nameLength, archive) != nameLength || fRead(value, 1, 4, archive) != 4)
            return false;
        for (byte j = 0; j < nameLength; ++j)
            name[j] ^= (byte)(0xFF - nameLength);

        DirectoryInfo directory;
        directory.path.assign(name, nameLength);
        directory.offset = (uint)value[0] | ((uint)value[1] << 8) | ((uint)value[2] << 16) | ((uint)value[3] << 24);
        directories.push_back(directory);
    }

    long tableEnd = fTell(archive);
    if (tableEnd < 0 || (uint)tableEnd > headerSize)
        return false;

    uint dataSize = (uint)archiveSize - headerSize;
    for (size_t i = 0; i < directories.size(); ++i) {
        uint directoryEnd = i + 1 < directories.size() ? directories[i + 1].offset : dataSize;
        if (directories[i].offset > directoryEnd || directoryEnd > dataSize)
            return false;

        uint position = headerSize + directories[i].offset;
        uint end = headerSize + directoryEnd;
        if (fSeek(archive, position, SEEK_SET) < 0)
            return false;

        while (position < end) {
            byte nameLength = 0;
            if (end - position < 1 || fRead(&nameLength, 1, 1, archive) != 1 || !nameLength)
                return false;
            ++position;
            if (nameLength > end - position || end - position - nameLength < 4)
                return false;

            char name[0x100];
            if (fRead(name, 1, nameLength, archive) != nameLength || fRead(value, 1, 4, archive) != 4)
                return false;
            position += nameLength + 4;
            for (byte j = 0; j < nameLength; ++j)
                name[j] ^= 0xFF;

            uint size = (uint)value[0] | ((uint)value[1] << 8) | ((uint)value[2] << 16) | ((uint)value[3] << 24);
            if (size > end - position || files.size() >= RETRO_PACKFILE_COUNT * RETRO_PACK_COUNT)
                return false;

            RSDKV3FileInfo file;
            file.fileName = NormalizePackPath((directories[i].path + std::string(name, nameLength)).c_str());
            file.offset = (int)position;
            file.fileSize = (int)size;
            file.packID = archiveID;
            files.push_back(file);
            position += size;
            if (fSeek(archive, position, SEEK_SET) < 0)
                return false;
        }
    }

    return true;
}

static const RSDKV3FileInfo *FindV3File(const char *filePath)
{
    std::string path = NormalizePackPath(filePath);
    for (const RSDKV3FileInfo &file : rsdkContainer.v3Files) {
        if (rsdkContainer.packFormats[file.packID] == RSDK_PACK_FORMAT_V3 && file.fileName == path)
            return &file;
    }

    if (path.compare(0, 9, "bytecode/") == 0) {
        path = "data/scripts/bytecode/" + path.substr(9);
        for (const RSDKV3FileInfo &file : rsdkContainer.v3Files) {
            if (rsdkContainer.packFormats[file.packID] == RSDK_PACK_FORMAT_V3 && file.fileName == path)
                return &file;
        }
    }
    if (path == "data/game/creditsmobile.txt") {
        path = "data/game/credits_mobile.txt";
        for (const RSDKV3FileInfo &file : rsdkContainer.v3Files) {
            if (rsdkContainer.packFormats[file.packID] == RSDK_PACK_FORMAT_V3 && file.fileName == path)
                return &file;
        }
    }
    return nullptr;
}

static bool LoadV3File(const char *filePath, FileInfo *fileInfo)
{
    const RSDKV3FileInfo *file = FindV3File(filePath);
    if (!file)
        return false;

    cFileHandle = fOpen(rsdkContainer.packNames[file->packID], "rb");
    if (!cFileHandle) {
        PrintLog("Couldn't open RSDKv3 data file '%s'", rsdkContainer.packNames[file->packID]);
        return false;
    }

    fSeek(cFileHandle, 0, SEEK_END);
    fileSize = (int)fTell(cFileHandle);
    vFileSize = file->fileSize;
    virtualFileOffset = file->offset;
    readPos = file->offset;
    readSize = 0;
    bufferPosition = 0;
    packID = file->packID;
    useEncryption = true;
    useV3Encryption = true;
    InitializeV3Encryption(vFileSize);
    fSeek(cFileHandle, virtualFileOffset, SEEK_SET);

    StrCopy(fileInfo->fileName, filePath);
    fileInfo->readPos = readPos;
    fileInfo->fileSize = fileSize;
    fileInfo->vfileSize = vFileSize;
    fileInfo->virtualFileOffset = virtualFileOffset;
    fileInfo->eStringNo = eStringNo;
    fileInfo->eStringPosA = eStringPosA;
    fileInfo->eStringPosB = eStringPosB;
    fileInfo->eNybbleSwap = eNybbleSwap;
    fileInfo->bufferPosition = bufferPosition;
    fileInfo->useEncryption = true;
    fileInfo->useV3Encryption = true;
    fileInfo->packID = file->packID;
#if !RETRO_USE_ORIGINAL_CODE
    fileInfo->usingDataPack = true;
#endif

    Engine.usingDataFile = true;
    return true;
}

bool CheckRSDKFile(const char *filePath)
{
    FileInfo info;

    char filePathBuffer[0x100];
#if RETRO_PLATFORM == RETRO_OSX
    char pathBuf[0x100];
    sprintf(pathBuf, "%s/%s", gamePath, filePath);
    sprintf(filePathBuffer, "%s", pathBuf);
#else
    sprintf(filePathBuffer, "%s", filePath);
#endif

    cFileHandle = fOpen(filePathBuffer, "rb");
    if (cFileHandle) {
        byte signature[6];
        const byte v4Signature[6] = { 'R', 'S', 'D', 'K', 'v', 'B' };
        if (fRead(signature, 1, sizeof(signature), cFileHandle) != sizeof(signature)) {
            fClose(cFileHandle);
            cFileHandle = NULL;
            return false;
        }

        if (memcmp(signature, v4Signature, sizeof(signature))) {
            if (rsdkContainer.packCount >= RETRO_PACK_COUNT) {
                fClose(cFileHandle);
                cFileHandle = NULL;
                PrintLog("Couldn't load RSDKv3 datapack '%s': pack limit reached", filePathBuffer);
                return false;
            }

            fSeek(cFileHandle, 0, SEEK_END);
            int archiveSize = (int)fTell(cFileHandle);
            std::vector<RSDKV3FileInfo> v3Files;
            if (archiveSize < 0 || !ReadV3ArchiveFiles(cFileHandle, archiveSize, rsdkContainer.packCount, v3Files)) {
                fClose(cFileHandle);
                cFileHandle = NULL;
                PrintLog("Couldn't load datapack '%s': unsupported archive format", filePathBuffer);
                return false;
            }

            StrCopy(rsdkContainer.packNames[rsdkContainer.packCount], filePathBuffer);
            rsdkContainer.packFormats[rsdkContainer.packCount] = RSDK_PACK_FORMAT_V3;
            rsdkContainer.v3Files.insert(rsdkContainer.v3Files.end(), v3Files.begin(), v3Files.end());
            ++rsdkContainer.packCount;
            Engine.usingDataFile = true;
#if !RETRO_USE_ORIGINAL_CODE
            Engine.usingDataFile_Config = true;
#endif

            fClose(cFileHandle);
            cFileHandle = NULL;
            if (LoadFile("Bytecode/GlobalCode.bin", &info)) {
                Engine.usingBytecode = true;
                CloseFile();
            }
            PrintLog("loaded RSDKv3 datapack '%s'", filePathBuffer);
            return true;
        }

        if (rsdkContainer.packCount >= RETRO_PACK_COUNT) {
            fClose(cFileHandle);
            cFileHandle = NULL;
            PrintLog("Couldn't load datapack '%s': pack limit reached", filePathBuffer);
            return false;
        }

        Engine.usingDataFile = true;
#if !RETRO_USE_ORIGINAL_CODE
        Engine.usingDataFile_Config = true;
#endif

        StrCopy(rsdkContainer.packNames[rsdkContainer.packCount], filePathBuffer);
        rsdkContainer.packFormats[rsdkContainer.packCount] = RSDK_PACK_FORMAT_V4;

        byte b[4];
        fRead(&b, 2, 1, cFileHandle);
        ushort fileCount = (b[1] << 8) | (b[0] << 0);
        for (int f = 0; f < fileCount; ++f) {
            for (int y = 0; y < 4; ++y) {
                fRead(b, 1, 4, cFileHandle);
                rsdkContainer.files[f].hash[y] = (b[0] << 24) | (b[1] << 16) | (b[2] << 8) | (b[3] << 0);
            }

            fRead(b, 4, 1, cFileHandle);
            rsdkContainer.files[f].offset = (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | (b[0] << 0);
            fRead(b, 4, 1, cFileHandle);
            rsdkContainer.files[f].filesize = (b[3] << 24) | (b[2] << 16) | (b[1] << 8) | (b[0] << 0);

            rsdkContainer.files[f].encrypted = (rsdkContainer.files[f].filesize & 0x80000000);
            rsdkContainer.files[f].filesize &= 0x7FFFFFFF;

            rsdkContainer.files[f].packID = rsdkContainer.packCount;

            rsdkContainer.fileCount++;
        }

        fClose(cFileHandle);
        cFileHandle = NULL;
        if (LoadFile("Bytecode/GlobalCode.bin", &info)) {
            Engine.usingBytecode = true;
            CloseFile();
        }
        PrintLog("loaded datapack '%s'", filePathBuffer);

        rsdkContainer.packCount++;
        return true;
    }
    else {
        Engine.usingDataFile = false;
#if !RETRO_USE_ORIGINAL_CODE
        Engine.usingDataFile_Config = false;
#endif
        cFileHandle = NULL;

        if (LoadFile("Bytecode/GlobalCode.bin", &info)) {
            Engine.usingBytecode = true;
            CloseFile();
        }
        PrintLog("Couldn't load datapack '%s'", filePathBuffer);
        return false;
    }
}

#if !RETRO_USE_ORIGINAL_CODE
int CheckFileInfo(const char *filepath)
{
    char pathBuf[0x100];
    StrCopy(pathBuf, filepath);
    uint hash[4];
    int len = StrLength(pathBuf);
    GenerateMD5FromString(pathBuf, len, &hash[0], &hash[1], &hash[2], &hash[3]);

    for (int f = 0; f < rsdkContainer.fileCount; ++f) {
        RSDKFileInfo *file = &rsdkContainer.files[f];

        bool match = true;
        for (int h = 0; h < 4; ++h) {
            if (hash[h] != file->hash[h]) {
                match = false;
                break;
            }
        }
        if (!match)
            continue;

        return f;
    }
    return -1;
}

inline bool ends_with(std::string const &value, std::string const &ending)
{
    if (ending.size() > value.size())
        return false;
    return std::equal(ending.rbegin(), ending.rend(), value.rbegin());
}
#endif

bool LoadFile(const char *filePath, FileInfo *fileInfo)
{
    MEM_ZEROP(fileInfo);
    if (StrComp(filePath, "Data/Game/GameConfig.bin"))
        usingV3DataFolder = false;

    if (cFileHandle)
        fClose(cFileHandle);

    char filePathBuf[0x100];
    StrCopy(filePathBuf, filePath);
    bool forceFolder = false;
    bool allowV3FolderFallback = false;
#if RETRO_USE_MOD_LOADER
    // Fixes ".ani" ".Ani" bug and any other case differences
    char pathLower[0x100];
    memset(pathLower, 0, sizeof(char) * 0x100);
    for (int c = 0; c < strlen(filePathBuf); ++c) {
        pathLower[c] = tolower(filePathBuf[c]);
    }

    bool addPath = true;
    int m = activeMod != -1 ? activeMod : 0; 
    for (; m < modList.size(); ++m) {
        if (modList[m].active) {
            std::map<std::string, std::string>::const_iterator iter = modList[m].fileMap.find(pathLower);
            if (iter != modList[m].fileMap.cend()) {
                StrCopy(filePathBuf, iter->second.c_str());
                forceFolder = true;
                addPath     = false;
                break;
            }
        }
        if (activeMod != -1)
            break;
    }

    if (forceUseScripts && !forceFolder) {
        if (std::string(filePathBuf).rfind("Data/Scripts/", 0) == 0 && ends_with(std::string(filePathBuf), "txt")) {
            // is a script, since those dont exist normally, load them from "scripts/"
            forceFolder   = true;
            Engine.usingDataFile = false;
            addPath              = true;
            std::string fStr     = std::string(filePathBuf);
            fStr.erase(fStr.begin(), fStr.begin() + 5); // remove "Data/"
            StrCopy(filePathBuf, fStr.c_str());
        }
    }
#endif

#if RETRO_PLATFORM == RETRO_OSX || RETRO_PLATFORM == RETRO_ANDROID
#if RETRO_USE_MOD_LOADER
    if (addPath) {
#else
    if (true) {
#endif
        char pathBuf[0x100];
        sprintf(pathBuf, "%s/%s", gamePath, filePathBuf);
        sprintf(filePathBuf, "%s", pathBuf);
    }
#endif

    cFileHandle = NULL;
#if !RETRO_USE_ORIGINAL_CODE
    StringLowerCase(fileInfo->fileName, filePath);
    StrCopy(fileName, fileInfo->fileName);

    int fileIndex = CheckFileInfo(fileName);
    if (fileIndex != -1 && !forceFolder) {
        RSDKFileInfo *file = &rsdkContainer.files[fileIndex];
        packID      = file->packID;
        cFileHandle = fOpen(rsdkContainer.packNames[file->packID], "rb");
        if (cFileHandle) {
            fSeek(cFileHandle, 0, SEEK_END);
            fileSize = (int)fTell(cFileHandle);

            vFileSize         = file->filesize;
            virtualFileOffset = file->offset;
            readPos           = file->offset;
            readSize          = 0;
            bufferPosition    = 0;
            fSeek(cFileHandle, virtualFileOffset, SEEK_SET);

            useEncryption = file->encrypted;
            useV3Encryption = false;
            memset(fileInfo->encryptionStringA, 0, 0x10 * sizeof(byte));
            memset(fileInfo->encryptionStringB, 0, 0x10 * sizeof(byte));
            if (useEncryption) {
                GenerateELoadKeys(vFileSize, (vFileSize >> 1) + 1);
                eStringNo   = (vFileSize & 0x1FC) >> 2;
                eStringPosA = 0;
                eStringPosB = 8;
                eNybbleSwap = 0;
                memcpy(fileInfo->encryptionStringA, encryptionStringA, 0x10 * sizeof(byte));
                memcpy(fileInfo->encryptionStringB, encryptionStringB, 0x10 * sizeof(byte));
            }

            fileInfo->readPos           = readPos;
            fileInfo->fileSize          = fileSize;
            fileInfo->vfileSize         = vFileSize;
            fileInfo->virtualFileOffset = virtualFileOffset;
            fileInfo->eStringNo         = eStringNo;
            fileInfo->eStringPosB       = eStringPosB;
            fileInfo->eStringPosA       = eStringPosA;
            fileInfo->eNybbleSwap       = eNybbleSwap;
            fileInfo->bufferPosition    = bufferPosition;
            fileInfo->useEncryption     = useEncryption;
            fileInfo->packID            = packID;
            fileInfo->usingDataPack     = true;
            PrintLog("Loaded Data File '%s'", filePath);

            Engine.usingDataFile = true;

            return true;
        }
    }
#else
    if (Engine.usingDataFile && !forceFolder) {
        StringLowerCase(fileInfo->fileName, filePath);
        StrCopy(fileName, fileInfo->fileName);
        uint hash[4];
        int len = StrLength(fileInfo->fileName);
        GenerateMD5FromString(fileInfo->fileName, len, &hash[0], &hash[1], &hash[2], &hash[3]);

        for (int f = 0; f < rsdkContainer.fileCount; ++f) {
            RSDKFileInfo *file = &rsdkContainer.files[f];

            bool match = true;
            for (int h = 0; h < 4; ++h) {
                if (hash[h] != file->hash[h]) {
                    match = false;
                    break;
                }
            }
            if (!match)
                continue;

            packID      = file->packID;
            cFileHandle = fOpen(rsdkContainer.packNames[file->packID], "rb");
            if (cFileHandle) {
                fSeek(cFileHandle, 0, SEEK_END);
                fileSize = (int)fTell(cFileHandle);

                vFileSize         = file->filesize;
                virtualFileOffset = file->offset;
                readPos           = file->offset;
                readSize          = 0;
                bufferPosition    = 0;
                fSeek(cFileHandle, virtualFileOffset, SEEK_SET);

                useEncryption = file->encrypted;
                useV3Encryption = false;
                memset(fileInfo->encryptionStringA, 0, 0x10 * sizeof(byte));
                memset(fileInfo->encryptionStringB, 0, 0x10 * sizeof(byte));
                if (useEncryption) {
                    GenerateELoadKeys(vFileSize, (vFileSize >> 1) + 1);
                    eStringNo   = (vFileSize & 0x1FC) >> 2;
                    eStringPosA = 0;
                    eStringPosB = 8;
                    eNybbleSwap = 0;
                    memcpy(fileInfo->encryptionStringA, encryptionStringA, 0x10 * sizeof(byte));
                    memcpy(fileInfo->encryptionStringB, encryptionStringB, 0x10 * sizeof(byte));
                }

                fileInfo->readPos           = readPos;
                fileInfo->fileSize          = fileSize;
                fileInfo->vfileSize         = vFileSize;
                fileInfo->virtualFileOffset = virtualFileOffset;
                fileInfo->eStringNo         = eStringNo;
                fileInfo->eStringPosB       = eStringPosB;
                fileInfo->eStringPosA       = eStringPosA;
                fileInfo->eNybbleSwap       = eNybbleSwap;
                fileInfo->bufferPosition    = bufferPosition;
                fileInfo->useEncryption     = useEncryption;
                fileInfo->packID            = packID;
                fileInfo->usingDataPack     = true;
                PrintLog("Loaded Data File '%s'", filePath);

                return true;
            }
            else {
                break;
            }
        }
    }
#endif

    if (Engine.usingDataFile && !forceFolder) {
        if (LoadV3File(filePath, fileInfo)) {
            PrintLog("Loaded RSDKv3 Data File '%s'", filePath);
            return true;
        }

        for (int i = 0; i < rsdkContainer.packCount; ++i) {
            if (rsdkContainer.packFormats[i] == RSDK_PACK_FORMAT_V3) {
                allowV3FolderFallback = true;
                break;
            }
        }
        if (!allowV3FolderFallback) {
            PrintLog("Couldn't load file '%s'", filePath);
            return false;
        }
    }

    StrCopy(fileInfo->fileName, filePathBuf);
    StrCopy(fileName, fileInfo->fileName);

    cFileHandle = fOpen(fileInfo->fileName, "rb");
    if (!cFileHandle) {
        PrintLog("Couldn't load file '%s'", filePath);
        return false;
    }
    if (StrComp(filePath, "Data/Game/GameConfig.bin")) {
        byte titleLength = 0;
        byte markerLength = 0;
        char marker[6] = {};
        fSeek(cFileHandle, 0, SEEK_SET);
        bool isV3GameConfig = fRead(&titleLength, 1, 1, cFileHandle) == 1
                              && fSeek(cFileHandle, titleLength, SEEK_CUR) >= 0
                              && fRead(&markerLength, 1, 1, cFileHandle) == 1
                              && (markerLength == 4 || markerLength == 5)
                              && fRead(marker, 1, markerLength, cFileHandle) == markerLength
                              && memcmp(marker, "Data", 4) == 0;
        fSeek(cFileHandle, 0, SEEK_SET);
        usingV3DataFolder = isV3GameConfig;
    }
    virtualFileOffset = 0;
    fSeek(cFileHandle, 0, SEEK_END);
    fileInfo->fileSize = (int)fTell(cFileHandle);
    fileSize = fileInfo->vfileSize = fileInfo->fileSize;
    fSeek(cFileHandle, 0, SEEK_SET);
    readPos           = 0;
    fileInfo->readPos = readPos;
    packID = fileInfo->packID = -1;
    fileInfo->usingDataPack   = false;
    bufferPosition            = 0;
    readSize                  = 0;
    useEncryption             = false;
    useV3Encryption           = usingV3DataFolder || allowV3FolderFallback;
    fileInfo->useV3Encryption = useV3Encryption;

#if !RETRO_USE_ORIGINAL_CODE
    if (!allowV3FolderFallback)
        Engine.usingDataFile = false;
#endif

    PrintLog("Loaded File '%s'", filePath);
    return true;
}

static void ReadGameConfigString(char *dest, size_t destSize)
{
    byte length = 0;
    FileRead(&length, 1);

    size_t copySize = length;
    if (!dest || !destSize)
        copySize = 0;
    else if (copySize >= destSize)
        copySize = destSize - 1;

    if (copySize)
        FileRead(dest, (int)copySize);
    if (dest && destSize)
        dest[copySize] = 0;
    if (copySize < length)
        FileSkip(length - (int)copySize);
}

void ReadGameConfigHeader(bool isV3, char *windowText, size_t windowTextSize, char *description, size_t descriptionSize, bool applyPalette)
{
    ReadGameConfigString(windowText, windowTextSize);
    if (isV3)
        ReadGameConfigString(NULL, 0);
    ReadGameConfigString(description, descriptionSize);

    if (!isV3) {
        if (applyPalette) {
            byte color[3];
            for (int i = 0; i < 0x60; ++i) {
                FileRead(color, 3);
                SetPaletteEntry(-1, i, color[0], color[1], color[2]);
            }
        }
        else {
            FileSkip(0x60 * 3);
        }
    }
}

void GenerateELoadKeys(uint key1, uint key2)
{
    char buffer[0x20];
    uint hash[0x4];

    // StringA
    ConvertIntegerToString(buffer, key1);
    int len = StrLength(buffer);
    GenerateMD5FromString(buffer, len, &hash[0], &hash[1], &hash[2], &hash[3]);

#if !RETRO_USE_ORIGINAL_CODE
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) encryptionStringA[i * 4 + j] = (hash[i] >> (8 * (j ^ 3))) & 0xFF;
#else
    for (int y = 0; y < 0x10; y += 4) {
        encryptionStringA[y + 3] = hash[y + 0];
        encryptionStringA[y + 2] = hash[y + 1];
        encryptionStringA[y + 1] = hash[y + 2];
        encryptionStringA[y + 0] = hash[y + 3];
    }
#endif

    // StringB
    ConvertIntegerToString(buffer, key2);
    len = StrLength(buffer);
    GenerateMD5FromString(buffer, len, &hash[0], &hash[1], &hash[2], &hash[3]);

#if !RETRO_USE_ORIGINAL_CODE
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) encryptionStringB[i * 4 + j] = (hash[i] >> (8 * (j ^ 3))) & 0xFF;
#else
    for (int y = 0; y < 0x10; y += 4) {
        encryptionStringB[y + 3] = hash[y + 0];
        encryptionStringB[y + 2] = hash[y + 1];
        encryptionStringB[y + 1] = hash[y + 2];
        encryptionStringB[y + 0] = hash[y + 3];
    }
#endif
}

const uint ENC_KEY_2 = 0x24924925;
const uint ENC_KEY_1 = 0xAAAAAAAB;
int mulUnsignedHigh(uint arg1, int arg2) { return (int)(((unsigned long long)arg1 * (unsigned long long)arg2) >> 32); }

void FileRead(void *dest, int size)
{
    byte *data = (byte *)dest;
    memset(data, 0, size);

    if (readPos <= fileSize) {
        if (useEncryption) {
            while (size > 0) {
                if (bufferPosition == readSize)
                    FillFileBuffer();

                if (useV3Encryption) {
                    *data = DecryptV3Byte(fileBuffer[bufferPosition++]);
                }
                else {
                    *data = encryptionStringB[eStringPosB] ^ eStringNo ^ fileBuffer[bufferPosition++];
                    if (eNybbleSwap)
                        *data = ((*data << 4) + (*data >> 4)) & 0xFF;
                    *data ^= encryptionStringA[eStringPosA];

                    ++eStringPosA;
                    ++eStringPosB;
                    if (eStringPosA <= 0x0F) {
                        if (eStringPosB > 0x0C) {
                            eStringPosB = 0;
                            eNybbleSwap ^= 0x01;
                        }
                    }
                    else if (eStringPosB <= 0x08) {
                        eStringPosA = 0;
                        eNybbleSwap ^= 0x01;
                    }
                    else {
                        eStringNo += 2;
                        eStringNo &= 0x7F;

                        if (eNybbleSwap != 0) {
                            int key1    = mulUnsignedHigh(ENC_KEY_1, eStringNo);
                            int key2    = mulUnsignedHigh(ENC_KEY_2, eStringNo);
                            eNybbleSwap = 0;

                            int temp1 = key2 + (eStringNo - key2) / 2;
                            int temp2 = key1 / 8 * 3;

                            eStringPosA = eStringNo - temp1 / 4 * 7;
                            eStringPosB = eStringNo - temp2 * 4 + 2;
                        }
                        else {
                            int key1    = mulUnsignedHigh(ENC_KEY_1, eStringNo);
                            int key2    = mulUnsignedHigh(ENC_KEY_2, eStringNo);
                            eNybbleSwap = 1;

                            int temp1 = key2 + (eStringNo - key2) / 2;
                            int temp2 = key1 / 8 * 3;

                            eStringPosB = eStringNo - temp1 / 4 * 7;
                            eStringPosA = eStringNo - temp2 * 4 + 3;
                        }
                    }
                }

                ++data;
                --size;
            }
        }
        else {
            while (size > 0) {
                if (bufferPosition == readSize)
                    FillFileBuffer();

                *data++ = fileBuffer[bufferPosition++];
                size--;
            }
        }
    }
}

void FileSkip(int count)
{
    if (readPos <= fileSize) {
        if (useEncryption) {
            while (count > 0) {
                if (bufferPosition == readSize)
                    FillFileBuffer();
                ++bufferPosition;
                if (useV3Encryption) {
                    AdvanceV3EncryptionState();
                }
                else {
                    ++eStringPosA;
                    ++eStringPosB;
                    if (eStringPosA <= 0x0F) {
                        if (eStringPosB > 0x0C) {
                            eStringPosB = 0;
                            eNybbleSwap ^= 0x01;
                        }
                    }
                    else if (eStringPosB <= 0x08) {
                        eStringPosA = 0;
                        eNybbleSwap ^= 0x01;
                    }
                    else {
                        eStringNo += 2;
                        eStringNo &= 0x7F;

                        if (eNybbleSwap != 0) {
                            int key1    = mulUnsignedHigh(ENC_KEY_1, eStringNo);
                            int key2    = mulUnsignedHigh(ENC_KEY_2, eStringNo);
                            eNybbleSwap = 0;

                            int temp1 = key2 + (eStringNo - key2) / 2;
                            int temp2 = key1 / 8 * 3;

                            eStringPosA = eStringNo - temp1 / 4 * 7;
                            eStringPosB = eStringNo - temp2 * 4 + 2;
                        }
                        else {
                            int key1    = mulUnsignedHigh(ENC_KEY_1, eStringNo);
                            int key2    = mulUnsignedHigh(ENC_KEY_2, eStringNo);
                            eNybbleSwap = 1;

                            int temp1 = key2 + (eStringNo - key2) / 2;
                            int temp2 = key1 / 8 * 3;

                            eStringPosB = eStringNo - temp1 / 4 * 7;
                            eStringPosA = eStringNo - temp2 * 4 + 3;
                        }
                    }
                }

                --count;
            }
        }
        else {
            while (count > 0) {
                if (bufferPosition == readSize)
                    FillFileBuffer();
                bufferPosition++;
                count--;
            }
        }
    }
}

void GetFileInfo(FileInfo *fileInfo)
{
    StrCopy(fileInfo->fileName, fileName);
    fileInfo->bufferPosition    = bufferPosition;
    fileInfo->readPos           = readPos - readSize;
    fileInfo->fileSize          = fileSize;
    fileInfo->vfileSize         = vFileSize;
    fileInfo->virtualFileOffset = virtualFileOffset;
    fileInfo->eStringPosA       = eStringPosA;
    fileInfo->eStringPosB       = eStringPosB;
    fileInfo->eStringNo         = eStringNo;
    fileInfo->eNybbleSwap       = eNybbleSwap;
    fileInfo->useEncryption     = useEncryption;
    fileInfo->useV3Encryption   = useV3Encryption;
    fileInfo->packID            = packID;
    fileInfo->usingDataPack     = Engine.usingDataFile;
    memcpy(encryptionStringA, fileInfo->encryptionStringA, 0x10 * sizeof(byte));
    memcpy(encryptionStringB, fileInfo->encryptionStringB, 0x10 * sizeof(byte));
}

void SetFileInfo(FileInfo *fileInfo)
{
#if !RETRO_USE_ORIGINAL_CODE
    if (fileInfo->usingDataPack) {
#else
    if (Engine.usingDataFile) {
#endif
        cFileHandle = fOpen(rsdkContainer.packNames[fileInfo->packID], "rb");
        if (cFileHandle) {
            virtualFileOffset = fileInfo->virtualFileOffset;
            vFileSize         = fileInfo->vfileSize;
            fSeek(cFileHandle, 0, SEEK_END);
            fileSize = (int)fTell(cFileHandle);
            readPos  = fileInfo->readPos;
            fSeek(cFileHandle, readPos, SEEK_SET);
            FillFileBuffer();
            bufferPosition       = fileInfo->bufferPosition;
            eStringPosA          = fileInfo->eStringPosA;
            eStringPosB          = fileInfo->eStringPosB;
            eStringNo            = fileInfo->eStringNo;
            eNybbleSwap          = fileInfo->eNybbleSwap;
            useEncryption        = fileInfo->useEncryption;
            useV3Encryption      = fileInfo->useV3Encryption;
            packID               = fileInfo->packID;
            Engine.usingDataFile = fileInfo->usingDataPack;

            if (useEncryption && !useV3Encryption) {
                GenerateELoadKeys(vFileSize, (vFileSize >> 1) + 1);
            }
        }
    }
    else {
        StrCopy(fileName, fileInfo->fileName);
        cFileHandle       = fOpen(fileInfo->fileName, "rb");
        virtualFileOffset = 0;
        fileSize          = fileInfo->fileSize;
        readPos           = fileInfo->readPos;
        fSeek(cFileHandle, readPos, SEEK_SET);
        FillFileBuffer();
        bufferPosition       = fileInfo->bufferPosition;
        eStringPosA          = 0;
        eStringPosB          = 0;
        eStringNo            = 0;
        eNybbleSwap          = 0;
        useEncryption        = fileInfo->useEncryption;
        useV3Encryption      = fileInfo->useV3Encryption;
        packID               = fileInfo->packID;
        Engine.usingDataFile = fileInfo->usingDataPack;
    }
}

size_t GetFilePosition()
{
    if (Engine.usingDataFile)
        return bufferPosition + readPos - readSize - virtualFileOffset;
    else
        return bufferPosition + readPos - readSize;
}

void SetFilePosition(int newPos)
{
    if (useV3Encryption) {
        readPos = virtualFileOffset + newPos;
        InitializeV3Encryption(vFileSize);
        while (newPos > 0) {
            AdvanceV3EncryptionState();
            --newPos;
        }
    }
    else if (useEncryption) {
        readPos     = virtualFileOffset + newPos;
        eStringNo   = (vFileSize & 0x1FC) >> 2;
        eStringPosA = 0;
        eStringPosB = 8;
        eNybbleSwap = false;
        while (newPos) {
            ++eStringPosA;
            ++eStringPosB;
            if (eStringPosA <= 0x0F) {
                if (eStringPosB > 0x0C) {
                    eStringPosB = 0;
                    eNybbleSwap ^= 0x01;
                }
            }
            else if (eStringPosB <= 0x08) {
                eStringPosA = 0;
                eNybbleSwap ^= 0x01;
            }
            else {
                eStringNo += 2;
                eStringNo &= 0x7F;

                if (eNybbleSwap != 0) {
                    int key1    = mulUnsignedHigh(ENC_KEY_1, eStringNo);
                    int key2    = mulUnsignedHigh(ENC_KEY_2, eStringNo);
                    eNybbleSwap = 0;

                    int temp1 = key2 + (eStringNo - key2) / 2;
                    int temp2 = key1 / 8 * 3;

                    eStringPosA = eStringNo - temp1 / 4 * 7;
                    eStringPosB = eStringNo - temp2 * 4 + 2;
                }
                else {
                    int key1    = mulUnsignedHigh(ENC_KEY_1, eStringNo);
                    int key2    = mulUnsignedHigh(ENC_KEY_2, eStringNo);
                    eNybbleSwap = 1;

                    int temp1 = key2 + (eStringNo - key2) / 2;
                    int temp2 = key1 / 8 * 3;

                    eStringPosB = eStringNo - temp1 / 4 * 7;
                    eStringPosA = eStringNo - temp2 * 4 + 3;
                }
            }
            --newPos;
        }
    }
    else {
        if (Engine.usingDataFile)
            readPos = virtualFileOffset + newPos;
        else
            readPos = newPos;
    }
    fSeek(cFileHandle, readPos, SEEK_SET);
    FillFileBuffer();
}

bool ReachedEndOfFile()
{
    if (Engine.usingDataFile)
        return bufferPosition + readPos - readSize - virtualFileOffset >= vFileSize;
    else
        return bufferPosition + readPos - readSize >= fileSize;
}
