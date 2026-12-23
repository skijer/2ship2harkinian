#ifndef S2H_MOD_API_USER_FILES_H
#define S2H_MOD_API_USER_FILES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t structSize;
    uint8_t* data;
    uint64_t size;
    char name[256];
} S2HUserFile;

#define S2H_USER_FILE_MIN_SIZE (offsetof(S2HUserFile, name) + sizeof(((S2HUserFile*)0)->name))

// A picked file the mod reads in ranges instead of whole, for files too large to copy into memory (disc images).
typedef struct {
    uint32_t structSize;
    uint64_t size;
    char name[256];
    void* handle;
} S2HUserFileStream;

#define S2H_USER_FILE_STREAM_MIN_SIZE (offsetof(S2HUserFileStream, handle) + sizeof(((S2HUserFileStream*)0)->handle))

typedef struct {
    uint32_t structSize;
    const uint8_t* rom;
    uint64_t romSize;
    const char* zapdAssetMask;
    const char* zapdAssetRoot;
    const char* xmlDir;
    const char* configPath;
    const char* filelistDir;
    const char* outputFileName;
} S2HRomExtractRequest;

#define S2H_ROM_EXTRACT_REQUEST_MIN_SIZE \
    (offsetof(S2HRomExtractRequest, outputFileName) + sizeof(((S2HRomExtractRequest*)0)->outputFileName))

bool UserFiles_Pick(const char* title, const char* filterName, const char* filterPatterns, S2HUserFile* file);
void UserFiles_Free(S2HUserFile* file);
bool UserFiles_Open(const char* title, const char* filterName, const char* filterPatterns, S2HUserFileStream* file);
bool UserFiles_Read(S2HUserFileStream* file, uint64_t offset, void* buffer, uint64_t size);
void UserFiles_Close(S2HUserFileStream* file);
bool UserFiles_MountArchive(const char* title);
bool UserFiles_SaveToMods(const char* fileName, const void* data, uint64_t size);
uint32_t UserFiles_ReadMods(const char* extensions,
                            bool (*visit)(const char* path, const uint8_t* data, uint64_t size, void* userData),
                            void* userData);
bool UserFiles_ExtractRomToMods(const S2HRomExtractRequest* request);
bool UserFiles_HasModArchiveFile(const char* fileName);

#ifdef __cplusplus
}

#include <filesystem>

void UserFiles_ApplyPending(const std::filesystem::path& modsDirectory);
#endif

#endif
