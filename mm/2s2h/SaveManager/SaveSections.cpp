#include "SaveSections.h"

#include <map>
#include <unordered_map>

#include <spdlog/spdlog.h>

#include "SaveManager.h"
#include "2s2h/GameInteractor/GameInteractor.h"

extern "C" {
#include "z64save.h"
#include "macros.h"
#include "src/overlays/gamestates/ovl_file_choose/z_file_select.h"
extern FileSelectState* gFileSelectState;
}

namespace {

struct Section {
    SaveSectionWrite write;
    SaveSectionRead read;
};

std::map<std::string, Section> sSections;
std::unordered_map<std::string, nlohmann::json> sLastReadByFile;
// The slot File Select just created: the sections in memory belong to it until the game loads a file.
std::string sCreatedSlot;

const char* VariantKey(bool isOwlSave) {
    return isOwlSave ? "owl" : "newCycle";
}

std::string GetSlotName(const std::string& fileName) {
    const std::string backupSuffix = "backup.json";
    std::string slotName = fileName;
    if (slotName.ends_with(backupSuffix)) {
        slotName.replace(slotName.size() - backupSuffix.size(), backupSuffix.size(), ".json");
    }
    return slotName;
}

void RememberCreatedSlot(s16 fileNum) {
    sCreatedSlot = gFileSelectState != NULL ? GetSlotName(SaveManager_GetFileName(fileNum + 1)) : "";
}

// File Select also writes copied slots, whose sections are not the ones in memory.
bool CanWriteSlot(const std::string& fileName) {
    return gFileSelectState == NULL || (!sCreatedSlot.empty() && GetSlotName(fileName) == sCreatedSlot);
}

void ReadAll(const nlohmann::json& sections) {
    for (const auto& [name, section] : sSections) {
        const bool present = sections.is_object() && sections.contains(name);
        // One section a newer or older build wrote differently must not take the whole save down with it.
        try {
            section.read(present ? sections[name] : nlohmann::json());
        } catch (const std::exception& error) {
            SPDLOG_ERROR("Save section {} could not be read and starts empty: {}", name, error.what());
            section.read(nlohmann::json());
        }
    }
}

void RegisterHooksOnce() {
    static bool registered = false;
    if (registered) {
        return;
    }
    registered = true;

    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnSaveInit>([](s16 fileNum) {
        ReadAll(nlohmann::json());
        RememberCreatedSlot(fileNum);
    });
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnSaveLoad>([](s16 fileNum) {
        SaveSections_RereadLast(fileNum);
        sCreatedSlot.clear();
    });
}

} // namespace

extern "C" void SaveSections_RereadLast(int16_t fileNum) {
    auto lastRead = sLastReadByFile.find(SaveManager_GetFileName(fileNum + 1));
    ReadAll(lastRead == sLastReadByFile.end() ? nlohmann::json() : lastRead->second);
}

void SaveSections_Register(const std::string& name, SaveSectionWrite write, SaveSectionRead read) {
    RegisterHooksOnce();
    sSections[name] = { std::move(write), std::move(read) };
}

void SaveSections_Write(nlohmann::json& saveFile, bool isOwlSave, const std::string& fileName) {
    if (sSections.empty() || !CanWriteSlot(fileName)) {
        return;
    }
    nlohmann::json& variant = saveFile["sections"][VariantKey(isOwlSave)];
    for (const auto& [name, section] : sSections) {
        variant[name] = section.write();
    }
}

void SaveSections_RememberRead(const std::string& fileName, const nlohmann::json& saveFile, bool isOwlSave) {
    const char* key = VariantKey(isOwlSave);
    const bool present = saveFile.contains("sections") && saveFile["sections"].contains(key);
    sLastReadByFile[GetSlotName(fileName)] = present ? saveFile["sections"][key] : nlohmann::json();
}

void SaveSections_ForgetCreated(const std::string& fileName) {
    if (GetSlotName(fileName) == sCreatedSlot) {
        sCreatedSlot.clear();
    }
}
