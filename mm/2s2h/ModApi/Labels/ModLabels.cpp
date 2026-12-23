#include "ModLabels.h"
#include <algorithm>
#include <array>
#include <list>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <unordered_map>
#include <vector>
#include "2s2h/Enhancements/Trackers/TimeSplits/Timesplits.h"
#include "2s2h/ModApi/ModPermissions/ModPermissions.h"
#include "2s2h/ModApi/ModQuests/ModQuests.h"
extern "C" {
#include "z64.h"
#include "variables.h"
extern TexturePtr gItemIcons[131];
}
extern std::unordered_map<s16, const char*> sceneNames;
namespace {
using LabelKey = std::tuple<int32_t, int32_t, int32_t>;
using ItemIcons = std::array<TexturePtr, 131>;

// A quest mod's labels, latest value per label, applied only while the quest is awake.
struct QuestLabels {
    std::map<LabelKey, std::string> labels;
    std::optional<std::vector<S2HTimeSplit>> splits;
    bool clearsSplitGroups = false;
    std::map<uint32_t, std::vector<uint32_t>> splitGroups;
    std::map<uint32_t, uint32_t> icons;
};

struct LabelState {
    std::map<LabelKey, const char*> labels;
    std::unordered_map<s16, const char*> sceneNames;
    std::vector<TimesplitObject> splits;
    std::vector<TimesplitObject> sceneSplits;
    std::map<uint32_t, std::vector<uint32_t>> splitGroups;
    ItemIcons icons;
    bool customSplits;
};

// Never freed: scene names and saved label states keep pointers into it.
std::list<std::string> sNames;
std::map<LabelKey, const char*> labels;
ItemIcons originalIcons{};
bool haveIcons = false;
bool customSplits = false;
std::map<std::string, QuestLabels> sQuestLabels;
std::map<std::string, LabelState> sStateBeforeQuest;

const char* StoreName(const std::string& name) {
    return sNames.emplace_back(name).c_str();
}

void RememberOriginalIcons() {
    if (!haveIcons) {
        std::copy(std::begin(gItemIcons), std::end(gItemIcons), originalIcons.begin());
        haveIcons = true;
    }
}

LabelState TakeLabelState() {
    LabelState state;
    state.labels = labels;
    state.sceneNames = sceneNames;
    state.splits = splitObjectList;
    state.sceneSplits = sceneObjectList;
    state.splitGroups = itemSubMenuList;
    std::copy(std::begin(gItemIcons), std::end(gItemIcons), state.icons.begin());
    state.customSplits = customSplits;
    return state;
}

void PutLabelState(const LabelState& state) {
    labels = state.labels;
    sceneNames = state.sceneNames;
    splitObjectList = state.splits;
    sceneObjectList = state.sceneSplits;
    itemSubMenuList = state.splitGroups;
    std::copy(state.icons.begin(), state.icons.end(), std::begin(gItemIcons));
    customSplits = state.customSplits;
}

// The quest of the mod calling, or "" when the caller is the host or a mod without a quest.
std::string GetCallingQuest(const void* caller) {
    const ModIdentity* mod = ModPermissions_FindCaller(caller);
    const char* quest = mod != nullptr ? ModQuests_GetQuestOfMod(mod->name) : nullptr;
    return quest != nullptr ? quest : "";
}

// A quest's labels show only after the host wakes it: during its ModInit they are recorded, not written.
bool IsAppliedNow(const std::string& quest) {
    return quest.empty() || sStateBeforeQuest.contains(quest);
}

bool IsValidLabel(S2HLabelKind kind, int32_t index, const char* name) {
    return name != nullptr && index >= 0 && kind >= S2H_LABEL_ITEM && kind <= S2H_LABEL_TIMESTAMP &&
           (kind != S2H_LABEL_SCENE || index <= INT16_MAX);
}

void RenameSplits(std::vector<TimesplitObject>& splits, int32_t index, const char* name) {
    for (auto& split : splits) {
        if (split.splitId == static_cast<uint32_t>(index)) {
            split.splitName = name;
        }
    }
}

void WriteLabel(const LabelKey& key, const std::string& name) {
    const char* stored = StoreName(name);
    const auto [kind, language, index] = key;
    labels[key] = stored;
    if (kind == S2H_LABEL_SCENE) {
        sceneNames[static_cast<s16>(index)] = stored;
        RenameSplits(sceneObjectList, index, stored);
    } else {
        RenameSplits(splitObjectList, index, stored);
    }
}

bool IsValidSplits(const S2HTimeSplit* splits, uint32_t count) {
    if (splits == nullptr || count == 0 || count > 4096) {
        return false;
    }
    return std::all_of(splits, splits + count, [](const S2HTimeSplit& split) { return split.type <= SPLIT_TYPE_BOSS; });
}

// The names are copied: a quest's splits are written again each time it wakes.
std::vector<S2HTimeSplit> RecordSplits(const S2HTimeSplit* splits, uint32_t count) {
    std::vector<S2HTimeSplit> recorded(splits, splits + count);
    for (S2HTimeSplit& split : recorded) {
        split.name = StoreName(split.name != nullptr ? split.name : "");
    }
    return recorded;
}

void WriteSplits(const std::vector<S2HTimeSplit>& splits) {
    std::vector<TimesplitObject> items, scenes;
    for (const S2HTimeSplit& split : splits) {
        TimesplitObject object{};
        object.splitType = split.type;
        object.splitId = split.id;
        object.splitName = split.name;
        object.splitStatus = SPLIT_INACTIVE;
        const auto& old = split.type == SPLIT_TYPE_SCENE ? sceneObjectList : splitObjectList;
        for (const auto& prior : old) {
            if (prior.splitId == object.splitId && prior.splitType == object.splitType) {
                object.splitCurrentTime = prior.splitCurrentTime;
                object.splitPreviousBest = prior.splitPreviousBest;
                object.splitStatus = prior.splitStatus;
                break;
            }
        }
        (object.splitType == SPLIT_TYPE_SCENE ? scenes : items).push_back(std::move(object));
    }
    customSplits = true;
    splitObjectList = std::move(items);
    sceneObjectList = std::move(scenes);
}

void WriteSplitGroup(uint32_t id, const std::vector<uint32_t>& members) {
    if (members.empty()) {
        itemSubMenuList.erase(id);
    } else {
        itemSubMenuList[id] = members;
    }
}

void WriteItemIcon(uint32_t item, uint32_t source) {
    RememberOriginalIcons();
    gItemIcons[item] = originalIcons[source];
}

void WriteQuestLabels(const QuestLabels& quest) {
    if (quest.clearsSplitGroups) {
        itemSubMenuList.clear();
    }
    for (const auto& [id, members] : quest.splitGroups) {
        WriteSplitGroup(id, members);
    }
    for (const auto& [key, name] : quest.labels) {
        WriteLabel(key, name);
    }
    if (quest.splits.has_value()) {
        WriteSplits(*quest.splits);
    }
    for (const auto& [item, source] : quest.icons) {
        WriteItemIcon(item, source);
    }
}
} // namespace

bool ModLabels_HasCustomSplits() {
    return customSplits;
}

const char* ModLabels_Get(S2HLabelKind kind, int32_t language, int32_t index) {
    auto found = labels.find({ kind, language, index });
    if (found == labels.end()) {
        found = labels.find({ kind, -1, index });
    }
    return found == labels.end() ? nullptr : found->second;
}

bool ModLabels_Set(S2HLabelKind kind, int32_t language, int32_t index, const char* name) {
    if (!IsValidLabel(kind, index, name)) {
        return false;
    }
    const LabelKey key = { kind, language, index };
    const std::string quest = GetCallingQuest(MOD_CALLER_ADDRESS());
    if (!quest.empty()) {
        sQuestLabels[quest].labels[key] = name;
    }
    if (IsAppliedNow(quest)) {
        WriteLabel(key, name);
    }
    return true;
}

bool ModLabels_SetTimeSplits(const S2HTimeSplit* splits, uint32_t count) {
    if (!IsValidSplits(splits, count)) {
        return false;
    }
    const std::vector<S2HTimeSplit> recorded = RecordSplits(splits, count);
    const std::string quest = GetCallingQuest(MOD_CALLER_ADDRESS());
    if (!quest.empty()) {
        sQuestLabels[quest].splits = recorded;
    }
    if (IsAppliedNow(quest)) {
        WriteSplits(recorded);
    }
    return true;
}

bool ModLabels_SetTimeSplitGroup(uint32_t id, const uint32_t* members, uint32_t count) {
    if (count > 4096 || (count && members == nullptr)) {
        return false;
    }
    const std::vector<uint32_t> group =
        count ? std::vector<uint32_t>(members, members + count) : std::vector<uint32_t>();
    const std::string quest = GetCallingQuest(MOD_CALLER_ADDRESS());
    if (!quest.empty()) {
        sQuestLabels[quest].splitGroups[id] = group;
    }
    if (IsAppliedNow(quest)) {
        WriteSplitGroup(id, group);
    }
    return true;
}

void ModLabels_ClearTimeSplitGroups() {
    const std::string quest = GetCallingQuest(MOD_CALLER_ADDRESS());
    if (!quest.empty()) {
        sQuestLabels[quest].clearsSplitGroups = true;
        sQuestLabels[quest].splitGroups.clear();
    }
    if (IsAppliedNow(quest)) {
        itemSubMenuList.clear();
    }
}

bool ModLabels_SetItemIcon(uint32_t item, uint32_t source) {
    if (item >= originalIcons.size() || source >= originalIcons.size()) {
        return false;
    }
    const std::string quest = GetCallingQuest(MOD_CALLER_ADDRESS());
    if (!quest.empty()) {
        sQuestLabels[quest].icons[item] = source;
    }
    if (IsAppliedNow(quest)) {
        WriteItemIcon(item, source);
    }
    return true;
}

void ModLabels_WakeQuest(const std::string& quest) {
    sStateBeforeQuest[quest] = TakeLabelState();
    auto recorded = sQuestLabels.find(quest);
    if (recorded != sQuestLabels.end()) {
        WriteQuestLabels(recorded->second);
    }
}

void ModLabels_SleepQuest(const std::string& quest) {
    auto state = sStateBeforeQuest.find(quest);
    if (state == sStateBeforeQuest.end()) {
        return;
    }
    PutLabelState(state->second);
    sStateBeforeQuest.erase(state);
}
