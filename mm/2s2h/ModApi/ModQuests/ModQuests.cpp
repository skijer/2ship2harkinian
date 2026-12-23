#include "ModQuests.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <list>
#include <memory>

#include <libultraship/bridge/consolevariablebridge.h>
#include <nlohmann/json.hpp>
#include <ship/Context.h>
#include <ship/resource/ResourceManager.h>
#include <ship/resource/archive/ArchiveManager.h>
#include <spdlog/spdlog.h>

#include "2s2h/BenPort.h"
#include "2s2h/Fleet/FleetGame.h"
#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/ModApi/Labels/ModLabels.h"
#include "2s2h/SaveManager/SaveManager.h"
#include "2s2h/SaveManager/SaveSections.h"

extern "C" {
#include "z64.h"
#include "functions.h"
#include "variables.h"
#include "sequence.h"
extern PlayState* gPlayState;
void gfx_texture_cache_clear();
void OTRMessage_Reload();
}

namespace {

constexpr const char* kSaveSection = "modQuest";
constexpr const char* kGameWorldSetting = "mm";
constexpr size_t kLabelLength = 4;
constexpr int32_t kSlotCount = 3;
#define CVAR_TITLE_WORLD "gSettings.ModQuests.TitleWorld"
#define CVAR_LAST_WORLD "gModQuests.LastWorld"
#define CVAR_ADOPTED_PREFIX "gModQuests.Adopted."

struct ModQuest {
    ModQuestDeclaration declaration;
    std::string owner;
    std::vector<std::shared_ptr<Ship::Archive>> archives;
    bool isOnTop;
    bool isAwake;
};

// A list, not a vector: gated hooks keep pointers to isAwake.
std::list<ModQuest> sQuests;
// A char array, not a std::string: save sections may be written while the game thread changes the active quest.
char sActive[MOD_QUEST_KEY_SIZE] = "";
std::array<std::string, kSlotCount> sSlotQuests;
std::string sWorld;
const ModQuest* sChosen = nullptr;
bool sHasFinishedLoading = false;
// The last switch's unloaded resources: audio and draw calls may still point into them until the next switch.
std::vector<std::shared_ptr<Ship::IResource>> sReleased;

bool HasWindow() {
    return Ship::Context::GetRawInstance()->GetWindow() != nullptr;
}

std::shared_ptr<Ship::ArchiveManager> GetArchiveManager() {
    return Ship::Context::GetRawInstance()->GetResourceManager()->GetArchiveManager();
}

bool IsValidKey(const std::string& key) {
    if (key.empty() || key.size() >= MOD_QUEST_KEY_SIZE) {
        return false;
    }
    return std::all_of(key.begin(), key.end(), [](unsigned char character) {
        return std::isalnum(character) || character == '_' || character == '-';
    });
}

// The file plate draws its label with the file select font's capitals and digits only.
std::string FormatLabel(const std::string& label) {
    std::string text;
    for (unsigned char character : label) {
        if (text.size() == kLabelLength) {
            break;
        }
        if (std::isalnum(character)) {
            text += static_cast<char>(std::toupper(character));
        }
    }
    return text.empty() ? "MOD" : text;
}

ModQuest* FindQuest(const std::string& key) {
    auto quest = std::find_if(sQuests.begin(), sQuests.end(),
                              [&key](const ModQuest& candidate) { return candidate.declaration.key == key; });
    return quest == sQuests.end() ? nullptr : &*quest;
}

const ModQuest* FindQuestOfMod(const std::string& mod) {
    auto quest = std::find_if(sQuests.begin(), sQuests.end(),
                              [&mod](const ModQuest& candidate) { return candidate.owner == mod; });
    return quest == sQuests.end() ? nullptr : &*quest;
}

const ModQuest* GetQuestAt(uint32_t index) {
    if (index >= sQuests.size()) {
        return nullptr;
    }
    return &*std::next(sQuests.begin(), index);
}

std::string GetWorldOf(const std::string& key) {
    const ModQuest* quest = FindQuest(key);
    return quest != nullptr && quest->declaration.isRomhack ? key : "";
}

std::shared_ptr<Ship::Archive> FindMountedArchive(const std::string& pathOrFileName) {
    auto mounted = GetArchiveManager()->GetArchives();
    for (const auto& archive : *mounted) {
        if (archive->GetPath() == pathOrFileName ||
            std::filesystem::path(archive->GetPath()).filename().string() == pathOrFileName) {
            return archive;
        }
    }
    return nullptr;
}

const ModQuest* FindQuestOfArchive(const std::shared_ptr<Ship::Archive>& archive) {
    auto quest = std::find_if(sQuests.begin(), sQuests.end(), [&archive](const ModQuest& candidate) {
        return std::find(candidate.archives.begin(), candidate.archives.end(), archive) != candidate.archives.end();
    });
    return quest == sQuests.end() ? nullptr : &*quest;
}

void ReleaseCachedResources(const std::shared_ptr<Ship::Archive>& archive) {
    auto resources = Ship::Context::GetRawInstance()->GetResourceManager();
    auto files = archive->ListFiles();
    if (files == nullptr) {
        return;
    }
    for (const auto& [hash, path] : *files) {
        auto resource = resources->GetCachedResource(path, true);
        if (resource != nullptr) {
            sReleased.push_back(resource);
            resources->UnloadResource(path);
        }
    }
}

// The game reads the topmost copy of a file: sleeping worlds go under every archive, the awake one over them.
void StackArchives() {
    auto mounted = GetArchiveManager()->GetArchives();
    auto ordered = std::make_shared<std::vector<std::shared_ptr<Ship::Archive>>>();
    std::vector<std::shared_ptr<Ship::Archive>> awake;
    for (const ModQuest& quest : sQuests) {
        auto& destination = quest.isOnTop ? awake : *ordered;
        destination.insert(destination.end(), quest.archives.begin(), quest.archives.end());
    }
    for (const auto& archive : *mounted) {
        if (FindQuestOfArchive(archive) == nullptr) {
            ordered->push_back(archive);
        }
    }
    ordered->insert(ordered->end(), awake.begin(), awake.end());
    GetArchiveManager()->SetArchives(ordered);
}

void RefreshGameCaches() {
    OTRMessage_Reload();
    if (!HasWindow() || !sHasFinishedLoading) {
        return;
    }
    gfx_texture_cache_clear();
    Audio_SetSpec(gAudioSpecId);
}

bool ShouldBeAwake(const ModQuest& quest) {
    return quest.declaration.key == (quest.declaration.isRomhack ? sWorld : std::string(sActive));
}

void SetAwake(ModQuest& quest, bool isAwake) {
    if (quest.isAwake == isAwake) {
        return;
    }
    quest.isAwake = isAwake;
    if (isAwake) {
        ModLabels_WakeQuest(quest.declaration.key);
    } else {
        ModLabels_SleepQuest(quest.declaration.key);
    }
    GameInteractor::Instance->ExecuteHooks<GameInteractor::OnModQuestAwake>(quest.declaration.key.c_str(), isAwake);
}

// Sleepers first and newest first, so each puts back the labels it found when it woke.
void RefreshAwakeQuests() {
    for (auto quest = sQuests.rbegin(); quest != sQuests.rend(); ++quest) {
        if (!ShouldBeAwake(*quest)) {
            SetAwake(*quest, false);
        }
    }
    for (ModQuest& quest : sQuests) {
        if (ShouldBeAwake(quest)) {
            SetAwake(quest, true);
        }
    }
}

void SetWorld(const std::string& world) {
    std::vector<std::shared_ptr<Ship::Archive>> moved;
    for (ModQuest& quest : sQuests) {
        const bool isOnTop = quest.declaration.key == world;
        if (quest.isOnTop != isOnTop) {
            moved.insert(moved.end(), quest.archives.begin(), quest.archives.end());
            quest.isOnTop = isOnTop;
        }
    }
    sWorld = world;
    if (!moved.empty()) {
        sReleased.clear();
        for (const auto& archive : moved) {
            ReleaseCachedResources(archive);
        }
        StackArchives();
        RefreshGameCaches();
        SPDLOG_INFO("[ModQuests] World: {} ({} archive(s) moved, {} resource(s) to read again)",
                    world.empty() ? "the game's own" : world, moved.size(), sReleased.size());
    }
    RefreshAwakeQuests();
}

void SetActive(const std::string& key) {
    std::snprintf(sActive, sizeof(sActive), "%s", key.c_str());
}

void EnterFileWorld() {
    const std::string world = GetWorldOf(sActive);
    if (gPlayState != nullptr && world != sWorld) {
        SPDLOG_WARN("[ModQuests] A file of '{}' was loaded during play; its world waits for the title screen",
                    world.empty() ? "the game" : world);
        RefreshAwakeQuests();
    } else {
        SetWorld(world);
    }
    CVarSetString(CVAR_LAST_WORLD, world.c_str());
    CVarSave();
}

std::string GetTitleWorld() {
    const std::string setting = CVarGetString(CVAR_TITLE_WORLD, "");
    if (setting == kGameWorldSetting) {
        return "";
    }
    return GetWorldOf(setting.empty() ? CVarGetString(CVAR_LAST_WORLD, "") : setting);
}

// Always a key, "" for the game's own files: an empty section would read back as a missing one.
nlohmann::json WriteActive() {
    return { { "key", std::string(sActive) } };
}

void ReadActive(const nlohmann::json& section) {
    const std::string key = section.is_object() ? section.value("key", "") : "";
    SetActive(IsValidKey(key) ? key : "");
}

std::string ReadFileQuest(const nlohmann::json& saveFile) {
    if (!saveFile.contains("sections")) {
        return "";
    }
    for (const char* variant : { "newCycle", "owl" }) {
        const nlohmann::json& sections = saveFile["sections"];
        if (sections.contains(variant) && sections[variant].contains(kSaveSection)) {
            const std::string key = sections[variant][kSaveSection].value("key", "");
            if (!key.empty()) {
                return key;
            }
        }
    }
    return "";
}

// A file File Select just created isn't on disk yet: its slot keeps the quest StartNewFile gave it.
void RememberSlotQuest(s16 fileNum) {
    if (fileNum < 0 || fileNum >= kSlotCount) {
        return;
    }
    nlohmann::json saveFile;
    if (SaveManager_ReadSaveFile(SaveManager_GetFileName(fileNum + 1), saveFile) == 0) {
        sSlotQuests[fileNum] = ReadFileQuest(saveFile);
    }
}

// Runs after the save sections reset the new file, so the file's world is on top before its first save.
void StartNewFile(s16 fileNum) {
    if (sChosen != nullptr) {
        SetActive(sChosen->declaration.key);
        SPDLOG_INFO("[ModQuests] New file {} is '{}'", fileNum + 1, sActive);
    }
    sChosen = nullptr;
    if (fileNum >= 0 && fileNum < kSlotCount) {
        sSlotQuests[fileNum] = sActive;
    }
    EnterFileWorld();
}

// The title screen fakes a load of the last file to set up its cutscene: it never plays that file's quest.
void EnterLoadedFile(s16 fileNum) {
    if (gSaveContext.gameMode == GAMEMODE_TITLE_SCREEN) {
        ModQuests_LeaveFile();
        return;
    }
    EnterFileWorld();
}

bool IsUnclaimedVanillaFile(const nlohmann::json& saveFile) {
    if (!saveFile.contains("newCycleSave") || !ReadFileQuest(saveFile).empty()) {
        return false;
    }
    const nlohmann::json& shipSaveInfo = saveFile["newCycleSave"]["save"]["shipSaveInfo"];
    return shipSaveInfo.value("saveType", SAVETYPE_VANILLA) == SAVETYPE_VANILLA;
}

void AdoptFile(int32_t fileNum, nlohmann::json& saveFile, const std::string& key) {
    for (const char* variant : { "newCycle", "owl" }) {
        const bool hasVariant =
            std::string(variant) == "newCycle" ? saveFile.contains("newCycleSave") : saveFile.contains("owlSave");
        if (hasVariant) {
            saveFile["sections"][variant][kSaveSection] = { { "key", key } };
        }
    }
    SaveManager_WriteSaveFile(SaveManager_GetFileName(fileNum + 1), saveFile);
    SPDLOG_INFO("[ModQuests] File {} predates the quest '{}' and is now one of its files", fileNum + 1, key);
}

void AdoptOriginalFilesInto(const ModQuest& quest) {
    for (int32_t fileNum = 0; fileNum < kSlotCount; fileNum++) {
        nlohmann::json saveFile;
        if (SaveManager_ReadSaveFile(SaveManager_GetFileName(fileNum + 1), saveFile) != 0) {
            continue;
        }
        try {
            if (IsUnclaimedVanillaFile(saveFile)) {
                AdoptFile(fileNum, saveFile, quest.declaration.key);
            }
        } catch (const std::exception& exception) {
            SPDLOG_ERROR("[ModQuests] Could not give file {} to '{}': {}", fileNum + 1, quest.declaration.key,
                         exception.what());
        }
    }
}

// Fleet's hosted slots belong to its sessions, never to a quest.
void AdoptOriginalFiles() {
    if (FleetGame_IsHosted()) {
        return;
    }
    for (const ModQuest& quest : sQuests) {
        const std::string adoptedSetting = CVAR_ADOPTED_PREFIX + quest.declaration.key;
        if (!quest.declaration.adoptsOriginalFiles || CVarGetInteger(adoptedSetting.c_str(), 0) != 0) {
            continue;
        }
        AdoptOriginalFilesInto(quest);
        CVarSetInteger(adoptedSetting.c_str(), 1);
        CVarSave();
    }
}

} // namespace

void ModQuests_Init() {
    SaveSections_Register(kSaveSection, WriteActive, ReadActive);
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnSaveInit>(StartNewFile);
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnSaveLoad>(EnterLoadedFile);
    GameInteractor::Instance->RegisterGameHook<GameInteractor::OnFileSelectSaveLoad>(
        [](s16 fileNum, bool isOwlSave, SaveContext* saveContext) { RememberSlotQuest(fileNum); });
}

bool ModQuests_Declare(const ModQuestDeclaration& declaration, const std::string& owner,
                       const std::string& ownArchivePath) {
    if (!IsValidKey(declaration.key) || declaration.name.empty()) {
        SPDLOG_ERROR("[ModQuests] Mod '{}' declares a quest without a valid key or name", owner);
        return false;
    }
    if (FindQuest(declaration.key) != nullptr || FindQuestOfMod(owner) != nullptr) {
        SPDLOG_ERROR("[ModQuests] Mod '{}' declares the quest '{}', but the key or the mod already has one", owner,
                     declaration.key);
        return false;
    }
    // Its ModInit runs awake, as if its world were on top; FinishLoading puts it to sleep, so its mod puts back
    // what it wrote into the game's tables.
    ModQuest quest = { declaration, owner, {}, declaration.isRomhack, true };
    quest.declaration.label = FormatLabel(declaration.label);
    if (declaration.isRomhack) {
        std::vector<std::string> names = { ownArchivePath };
        names.insert(names.end(), declaration.worldArchives.begin(), declaration.worldArchives.end());
        for (const std::string& name : names) {
            auto archive = FindMountedArchive(name);
            if (archive == nullptr) {
                SPDLOG_ERROR("[ModQuests] The quest '{}' needs '{}', which isn't mounted", declaration.key, name);
                return false;
            }
            if (std::find(quest.archives.begin(), quest.archives.end(), archive) == quest.archives.end()) {
                quest.archives.push_back(archive);
            }
        }
    }
    sQuests.push_back(std::move(quest));
    SPDLOG_INFO("[ModQuests] '{}' adds the {} '{}' ({})", owner, declaration.isRomhack ? "romhack" : "mode",
                declaration.name, declaration.key);
    return true;
}

// Every quest falls asleep once all mods are loaded, so the title screen's wakes like any other and shows its labels.
// Mods mount over the game's files; every world but the title screen's goes under them before anything is drawn.
// Headless hosts (Fleet's seed workers) have no title screen and stay in the game's world.
void ModQuests_FinishLoading() {
    for (auto quest = sQuests.rbegin(); quest != sQuests.rend(); ++quest) {
        SetAwake(*quest, false);
    }
    SetWorld(HasWindow() ? GetTitleWorld() : "");
    sHasFinishedLoading = true;
    AdoptOriginalFiles();
}

const bool* ModQuests_GetAwakeFlag(const std::string& mod) {
    const ModQuest* quest = FindQuestOfMod(mod);
    return quest != nullptr ? &quest->isAwake : nullptr;
}

const char* ModQuests_GetQuestOfMod(const std::string& mod) {
    const ModQuest* quest = FindQuestOfMod(mod);
    return quest != nullptr ? quest->declaration.key.c_str() : nullptr;
}

std::vector<ModQuestWorld> ModQuests_ListTitleChoices() {
    std::vector<ModQuestWorld> choices = { { "", "Last Played" }, { kGameWorldSetting, "Majora's Mask" } };
    for (const ModQuest& quest : sQuests) {
        if (quest.declaration.isRomhack) {
            choices.push_back({ quest.declaration.key, quest.declaration.name });
        }
    }
    return choices.size() > 2 ? choices : std::vector<ModQuestWorld>();
}

std::string ModQuests_GetTitleChoice() {
    return CVarGetString(CVAR_TITLE_WORLD, "");
}

void ModQuests_SetTitleChoice(const std::string& key) {
    CVarSetString(CVAR_TITLE_WORLD, key.c_str());
    CVarSave();
}

extern "C" uint32_t ModQuests_Count(void) {
    return static_cast<uint32_t>(sQuests.size());
}

extern "C" const char* ModQuests_GetName(uint32_t index) {
    const ModQuest* quest = GetQuestAt(index);
    return quest != nullptr ? quest->declaration.name.c_str() : "";
}

extern "C" bool ModQuests_CanOpenFile(const char* fileQuest) {
    return fileQuest == nullptr || fileQuest[0] == '\0' || FindQuest(fileQuest) != nullptr;
}

extern "C" const char* ModQuests_GetFileLabel(const char* fileQuest) {
    if (fileQuest == nullptr || fileQuest[0] == '\0') {
        return nullptr;
    }
    const ModQuest* quest = FindQuest(fileQuest);
    return quest != nullptr ? quest->declaration.label.c_str() : "MOD";
}

extern "C" const char* ModQuests_GetSlotQuest(int32_t slot) {
    return slot >= 0 && slot < kSlotCount ? sSlotQuests[slot].c_str() : "";
}

extern "C" void ModQuests_ChooseModQuest(uint32_t index) {
    sChosen = GetQuestAt(index);
}

extern "C" void ModQuests_ChooseGameQuest(void) {
    sChosen = nullptr;
    ModQuests_ShowGameWorld();
}

extern "C" void ModQuests_LeaveFile(void) {
    sActive[0] = '\0';
    RefreshAwakeQuests();
}

extern "C" void ModQuests_ShowTitleWorld(void) {
    ModQuests_LeaveFile();
    SetWorld(GetTitleWorld());
}

extern "C" void ModQuests_ShowGameWorld(void) {
    SetWorld("");
}

extern "C" const char* ModQuests_GetActive(void) {
    return sActive[0] != '\0' ? sActive : nullptr;
}

extern "C" bool ModQuests_IsPathAsleep(const char* path) {
    if (path == nullptr || sQuests.empty()) {
        return false;
    }
    bool isInSleepingWorld = false;
    auto mounted = GetArchiveManager()->GetArchives();
    for (const auto& archive : *mounted) {
        if (!archive->HasFile(path)) {
            continue;
        }
        const ModQuest* quest = FindQuestOfArchive(archive);
        if (quest == nullptr || quest->isOnTop) {
            return false;
        }
        isInSleepingWorld = true;
    }
    return isInSleepingWorld;
}
