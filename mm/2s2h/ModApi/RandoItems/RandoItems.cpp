#include "2s2h/ModApi/RandoItems/RandoItems.h"

#include <algorithm>
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

#include <spdlog/spdlog.h>

#include "2s2h/ModApi/CustomItemRegistry/CustomItemRegistry.h"
#include "2s2h/ModApi/RandoOptions/RandoOptions.h"
#include "2s2h/Rando/Rando.h"
#include "2s2h/Rando/StaticData/StaticData.h"
#include "ShipUtils.h"

extern "C" {
#include "z64.h"
#include "functions.h"
#include "macros.h"
#include "variables.h"
// OPEN_DISPS redeclares these inside its body, which would give them C++ linkage here.
void FrameInterpolation_RecordOpenChild(const void* a, int b);
void FrameInterpolation_RecordCloseChild(void);
}

namespace {

constexpr int32_t FirstModRandoItem = RI_MAX + 1;
constexpr int32_t LastModRandoItem = UINT16_MAX;
constexpr int16_t DrawIconHalfSize = 16;

struct ModItem {
    std::string key;
    int32_t randoItem;
    uint16_t flag;
};

std::deque<ModItem> sItems;
std::unordered_map<std::string, size_t> sKeysToIndex;
std::unordered_map<int32_t, size_t> sRandoItemsToIndex;
std::vector<std::vector<uint16_t>> sPickupVariantFlags;
bool sArePickupVariantsStale = true;

uint32_t HashKey(const std::string& key) {
    uint32_t hash = 2166136261u;
    for (const unsigned char character : key) {
        hash = (hash ^ character) * 16777619u;
    }
    return hash;
}

int32_t ClaimRandoItem(const std::string& key) {
    constexpr uint32_t span = LastModRandoItem - FirstModRandoItem + 1;
    if (sItems.size() >= span) {
        return 0;
    }
    uint32_t offset = HashKey(key) % span;
    while (sRandoItemsToIndex.contains(FirstModRandoItem + static_cast<int32_t>(offset))) {
        offset = (offset + 1) % span;
    }
    return FirstModRandoItem + static_cast<int32_t>(offset);
}

const ModItem* Find(int32_t randoItem) {
    const auto found = sRandoItemsToIndex.find(randoItem);
    return found != sRandoItemsToIndex.end() ? &sItems[found->second] : nullptr;
}

void IndexPickupVariants() {
    sPickupVariantFlags.assign(sItems.size(), {});
    for (const ModItem& candidate : sItems) {
        const auto* pickup = CustomItemRegistry_GetPickupVariant(candidate.key.c_str());
        const auto owner = pickup != nullptr && pickup->itemKey != nullptr ? sKeysToIndex.find(pickup->itemKey)
                                                                            : sKeysToIndex.end();
        if (owner != sKeysToIndex.end()) {
            sPickupVariantFlags[owner->second].push_back(candidate.flag);
        }
    }
    sArePickupVariantsStale = false;
}

bool IsAnyPickupVariantOwned(size_t index, S2HRandoInfBank bank) {
    if (sArePickupVariantsStale) {
        IndexPickupVariants();
    }
    const std::vector<uint16_t>& flags = sPickupVariantFlags[index];
    return std::any_of(flags.begin(), flags.end(), [bank](uint16_t flag) { return RandoInfCustom_Get(bank, flag); });
}

const S2HCustomItemRandomizer* GetRandomizerBlock(const ModItem& item) {
    const S2HCustomItemDefinition* definition = CustomItemRegistry_Find(item.key.c_str());
    return definition != nullptr ? definition->randomizer : nullptr;
}

RandoItemType GetItemType(const S2HCustomItemRandomizer& block) {
    if (block.keyRing != nullptr) {
        return RITYPE_SMALL_KEY;
    }
    const bool isAdvancement = (block.flags & S2H_CUSTOM_ITEM_RANDO_ADVANCEMENT) != 0;
    return isAdvancement ? RITYPE_MAJOR : RITYPE_LESSER;
}

void BuildRow(const ModItem& item) {
    const S2HCustomItemRandomizer* block = GetRandomizerBlock(item);
    if (block == nullptr) {
        SPDLOG_ERROR("Randomizer item {} lost its definition", item.key);
        return;
    }
    Rando::StaticData::Items[static_cast<RandoItemId>(item.randoItem)] = { static_cast<RandoItemId>(item.randoItem),
                                                                           item.key.c_str(),
                                                                           "",
                                                                           item.key.c_str(),
                                                                           GetItemType(*block),
                                                                           ITEM_NONE,
                                                                           GI_NONE,
                                                                           GID_NONE };
}

RandoItemId GetSmallKey(uint8_t dungeon) {
    switch (dungeon) {
        case DUNGEON_SCENE_INDEX_WOODFALL_TEMPLE:
            return RI_WOODFALL_SMALL_KEY;
        case DUNGEON_SCENE_INDEX_SNOWHEAD_TEMPLE:
            return RI_SNOWHEAD_SMALL_KEY;
        case DUNGEON_SCENE_INDEX_GREAT_BAY_TEMPLE:
            return RI_GREAT_BAY_SMALL_KEY;
        case DUNGEON_SCENE_INDEX_STONE_TOWER_TEMPLE:
            return RI_STONE_TOWER_SMALL_KEY;
        default:
            SPDLOG_ERROR("Key ring names unknown dungeon {}", dungeon);
            return RI_UNKNOWN;
    }
}

bool IsKeyRingInSeed(const ModItem& item, const S2HKeyRing& keyRing) {
    const uint32_t placement = RANDO_SAVE_OPTIONS[RO_PLACEMENT_SMALL_KEYS];
    if (placement == RO_DUNGEON_ITEM_START_WITH || placement == RO_DUNGEON_ITEM_VANILLA) {
        return false;
    }
    return keyRing.isShuffled == nullptr ||
           keyRing.isShuffled(item.key.c_str(), gSaveContext.save.shipSaveInfo.rando.finalSeed);
}

void AddKeyRingToPool(const ModItem& item, const S2HKeyRing& keyRing, std::vector<RandoItemId>& itemPool) {
    if (!IsKeyRingInSeed(item, keyRing)) {
        return;
    }
    std::erase(itemPool, GetSmallKey(keyRing.dungeon));
    itemPool.push_back(static_cast<RandoItemId>(item.randoItem));
}

RandoItemType GetStyleType(S2HContainerStyle style, RandoItemType derived) {
    switch (style) {
        case S2H_CONTAINER_STYLE_NONE:
            return derived;
        case S2H_CONTAINER_STYLE_JUNK:
            return RITYPE_JUNK;
        case S2H_CONTAINER_STYLE_LESSER:
            return RITYPE_LESSER;
        case S2H_CONTAINER_STYLE_MAJOR:
            return RITYPE_MAJOR;
        case S2H_CONTAINER_STYLE_HEALTH:
            return RITYPE_HEALTH;
        case S2H_CONTAINER_STYLE_SMALL_KEY:
            return RITYPE_SMALL_KEY;
        case S2H_CONTAINER_STYLE_BOSS_KEY:
            return RITYPE_BOSS_KEY;
        case S2H_CONTAINER_STYLE_TOKEN:
            return RITYPE_SKULLTULA_TOKEN;
        case S2H_CONTAINER_STYLE_MASK:
            return RITYPE_MASK;
        case S2H_CONTAINER_STYLE_STRAY_FAIRY:
            return RITYPE_STRAY_FAIRY;
        case S2H_CONTAINER_STYLE_SOUL:
            return RITYPE_MAJOR;
        default:
            SPDLOG_WARN("[RandoItems] Unknown container style {}", static_cast<int>(style));
            return derived;
    }
}

bool HasPlentifulCopy(const S2HCustomItemRandomizer& block, const RandoSaveInfo& save) {
    if (save.randoSaveOptions[RO_PLENTIFUL_ITEMS] != RO_ITEM_POOL_PLENTIFUL) {
        return false;
    }
    if ((block.flags & S2H_CUSTOM_ITEM_RANDO_DUNGEON_REWARD) != 0) {
        return save.randoSaveOptions[RO_SHUFFLE_BOSS_REMAINS] == RO_GENERIC_YES;
    }
    return (block.flags & (S2H_CUSTOM_ITEM_RANDO_NO_EXTRA_COPY | S2H_CUSTOM_ITEM_RANDO_SONG)) == 0;
}

bool IsNativeTwinPooled(const S2HCustomItemRandomizer& block, const std::vector<RandoItemId>& itemPool) {
    return block.nativeTwin != 0 &&
           std::find(itemPool.begin(), itemPool.end(), static_cast<RandoItemId>(block.nativeTwin)) != itemPool.end();
}

RandoItemId PickPoolItem(const ModItem& item, const S2HCustomItemRandomizer& block) {
    if (block.poolSourceCount == 0) {
        return static_cast<RandoItemId>(item.randoItem);
    }
    return static_cast<RandoItemId>(block.poolSources[Ship_Random(0, block.poolSourceCount)]);
}

S2HRandoInfBank GetActiveBank() {
    return RandoInfCustom_GetActiveBank();
}

} // namespace

int32_t RandoItems_Register(const char* key) {
    if (key == nullptr || key[0] == '\0') {
        SPDLOG_ERROR("Rejected a randomizer item with no key");
        return 0;
    }
    const std::string name = key;
    const auto found = sKeysToIndex.find(name);
    if (found != sKeysToIndex.end()) {
        return sItems[found->second].randoItem;
    }

    const uint16_t flag = RandoInfCustom_Register(key);
    const int32_t randoItem = ClaimRandoItem(name);
    if (flag == RANDO_INF_CUSTOM_NONE || randoItem == 0) {
        return 0;
    }
    sKeysToIndex[name] = sItems.size();
    sRandoItemsToIndex[randoItem] = sItems.size();
    sItems.push_back({ name, randoItem, flag });
    sArePickupVariantsStale = true;
    if (GetRandomizerBlock(sItems.back()) != nullptr) {
        BuildRow(sItems.back());
    }
    return randoItem;
}

void RandoItems_RebuildRow(const char* key) {
    const auto found = key != nullptr ? sKeysToIndex.find(key) : sKeysToIndex.end();
    if (found != sKeysToIndex.end()) {
        BuildRow(sItems[found->second]);
    }
}

int32_t RandoItems_GetRandoGet(const char* key) {
    if (key == nullptr) {
        return 0;
    }
    const auto found = sKeysToIndex.find(key);
    return found != sKeysToIndex.end() ? sItems[found->second].randoItem : 0;
}

const char* RandoItems_GetKey(int32_t randoItem) {
    const ModItem* item = Find(randoItem);
    return item != nullptr ? item->key.c_str() : nullptr;
}

bool RandoItems_IsModItem(int32_t randoItem) {
    return Find(randoItem) != nullptr;
}

uint32_t RandoItems_GetCount(void) {
    return static_cast<uint32_t>(sItems.size());
}

int32_t RandoItems_GetAt(uint32_t index) {
    return index < sItems.size() ? sItems[index].randoItem : 0;
}

bool RandoItems_IsOwned(int32_t randoItem, S2HRandoInfBank bank) {
    const auto found = sRandoItemsToIndex.find(randoItem);
    if (found == sRandoItemsToIndex.end()) {
        return false;
    }
    const ModItem& item = sItems[found->second];
    if (bank == S2H_RANDO_INF_SAVE) {
        return CustomItemRegistry_IsOwned(item.key.c_str());
    }
    return RandoInfCustom_Get(bank, item.flag) || IsAnyPickupVariantOwned(found->second, bank);
}

void RandoItems_SetOwned(int32_t randoItem, S2HRandoInfBank bank, bool state) {
    const ModItem* item = Find(randoItem);
    if (item == nullptr) {
        return;
    }
    if (bank == S2H_RANDO_INF_SAVE) {
        CustomItemRegistry_SetOwned(item->key.c_str(), state);
        return;
    }
    RandoInfCustom_Set(bank, item->flag, state);
}

void RandoItems_BuildItemTable() {
    for (const ModItem& item : sItems) {
        if (GetRandomizerBlock(item) != nullptr) {
            BuildRow(item);
        }
    }
}

void RandoItems_AddToPool(const RandoSaveInfo& save, std::vector<RandoItemId>& itemPool,
                          std::vector<RandoItemId>& extraCopies) {
    for (const ModItem& item : sItems) {
        const S2HCustomItemRandomizer* block = GetRandomizerBlock(item);
        if (block == nullptr) {
            continue;
        }
        if (block->keyRing != nullptr) {
            AddKeyRingToPool(item, *block->keyRing, itemPool);
            continue;
        }
        if (block->poolModeOption != nullptr) {
            const bool match = RandoOptions_GetForSeed(block->poolModeOption) == block->poolModeValue;
            if (match == block->poolModeInvert) {
                continue;
            }
        }
        const uint32_t optionCount =
            block->poolCountOption != nullptr ? RandoOptions_GetForSeed(block->poolCountOption) : 0;
        const uint32_t count = block->poolCount + optionCount;
        if (count == 0 || IsNativeTwinPooled(*block, itemPool)) {
            continue;
        }
        const bool isDropped = save.randoSaveOptions[RO_PLENTIFUL_ITEMS] == RO_ITEM_POOL_SCARCE &&
                               (block->flags & S2H_CUSTOM_ITEM_RANDO_SCARCE_DROP) != 0;
        for (uint32_t i = isDropped ? 1 : 0; i < count; i++) {
            itemPool.push_back(PickPoolItem(item, *block));
        }
        if (HasPlentifulCopy(*block, save)) {
            extraCopies.push_back(PickPoolItem(item, *block));
        }
    }
}

void RandoItems_OwnNativeTwin(RandoItemId nativeItem) {
    for (const ModItem& item : sItems) {
        const S2HCustomItemRandomizer* block = GetRandomizerBlock(item);
        if (block != nullptr && block->nativeTwin != 0 && block->nativeTwin == nativeItem) {
            RandoItems_SetOwned(item.randoItem, GetActiveBank(), true);
        }
    }
}

void RandoItems_Give(RandoItemId randoItemId) {
    const ModItem* item = Find(randoItemId);
    if (item == nullptr) {
        return;
    }
    const S2HRandoInfBank bank = GetActiveBank();
    if (bank == S2H_RANDO_INF_SAVE) {
        CustomItemRegistry_ReceiveGetItem(item->key.c_str());
    } else {
        RandoItems_SetOwned(randoItemId, bank, true);
    }
}

void RandoItems_Remove(RandoItemId randoItemId) {
    RandoItems_SetOwned(randoItemId, GetActiveBank(), false);
}

void RandoItems_SeedLogicBank() {
    sArePickupVariantsStale = true;
    for (const ModItem& item : sItems) {
        RandoInfCustom_Set(S2H_RANDO_INF_LOGIC, item.flag, CustomItemRegistry_IsOwned(item.key.c_str()));
    }
}

const S2HKeyRing* RandoItems_GetKeyRing(RandoItemId randoItemId) {
    const ModItem* item = Find(randoItemId);
    const S2HCustomItemRandomizer* block = item != nullptr ? GetRandomizerBlock(*item) : nullptr;
    return block != nullptr ? block->keyRing : nullptr;
}

RandoItemType RandoItems_GetContainerType(RandoItemId randoItemId) {
    const RandoItemType derived = Rando::StaticData::Items[randoItemId].randoItemType;
    const ModItem* item = Find(randoItemId);
    const S2HCustomItemRandomizer* block = item != nullptr ? GetRandomizerBlock(*item) : nullptr;
    return block != nullptr ? GetStyleType(static_cast<S2HContainerStyle>(block->containerStyle), derived) : derived;
}

S2HContainerStyle RandoItems_GetDeclaredContainerStyle(RandoItemId randoItemId) {
    const ModItem* item = Find(randoItemId);
    const S2HCustomItemRandomizer* block = item != nullptr ? GetRandomizerBlock(*item) : nullptr;
    return block != nullptr ? static_cast<S2HContainerStyle>(block->containerStyle) : S2H_CONTAINER_STYLE_NONE;
}

const char* RandoItems_GetContainerSet(RandoItemId randoItemId) {
    const ModItem* item = Find(randoItemId);
    const S2HCustomItemRandomizer* block = item != nullptr ? GetRandomizerBlock(*item) : nullptr;
    return block != nullptr ? block->containerSet : nullptr;
}

const char* RandoItems_GetIconPath(RandoItemId randoItemId) {
    const ModItem* item = Find(randoItemId);
    return item != nullptr ? CustomItemRegistry_ResolveTexture(item->key.c_str(), S2H_ITEM_ICON_INVENTORY) : nullptr;
}

// Outside the anonymous namespace: OPEN_DISPS redeclares the interpolation hooks in its body, and inside one they
// get C++ linkage and fail to link.
void RandoItems_Draw(RandoItemId randoItemId) {
    if (gPlayState == nullptr) {
        return;
    }
    const char* key = RandoItems_GetKey(randoItemId);
    const auto* definition = CustomItemRegistry_Find(key);
    if (definition != nullptr &&
        (definition->getItemModelPath != nullptr || definition->getItemEntry.drawFunc != nullptr)) {
        CustomItemRegistry_DrawAcquisition(key, gPlayState);
        return;
    }
    const char* icon = RandoItems_GetIconPath(randoItemId);
    if (icon == nullptr) {
        return;
    }

    OPEN_DISPS(gPlayState->state.gfxCtx);

    Gfx_SetupDL25_Xlu(gPlayState->state.gfxCtx);
    Matrix_ReplaceRotation(&gPlayState->billboardMtxF);
    MATRIX_FINALIZE_AND_LOAD(POLY_XLU_DISP++, gPlayState->state.gfxCtx);

    Vtx* vertices = static_cast<Vtx*>(GRAPH_ALLOC(gPlayState->state.gfxCtx, 4 * sizeof(Vtx)));
    const int16_t half = DrawIconHalfSize;
    vertices[0] = VTX(-half, half, 0, 0, 0, 255, 255, 255, 255);
    vertices[1] = VTX(half, half, 0, 32 << 5, 0, 255, 255, 255, 255);
    vertices[2] = VTX(-half, -half, 0, 0, 32 << 5, 255, 255, 255, 255);
    vertices[3] = VTX(half, -half, 0, 32 << 5, 32 << 5, 255, 255, 255, 255);

    // Setup DL 25 is lit and two-cycle: the corners carry colours, not normals, and a second texel read is stale.
    gSPClearGeometryMode(POLY_XLU_DISP++, G_CULL_BOTH | G_LIGHTING);
    gDPSetCombineMode(POLY_XLU_DISP++, G_CC_MODULATEIA_PRIM, G_CC_PASS2);
    gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, 255, 255, 255, 255);
    gDPLoadTextureBlock(POLY_XLU_DISP++, icon, G_IM_FMT_RGBA, G_IM_SIZ_32b, 32, 32, 0, G_TX_CLAMP, G_TX_CLAMP,
                        G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD, G_TX_NOLOD);
    gSPVertex(POLY_XLU_DISP++, reinterpret_cast<uintptr_t>(vertices), 4, 0);
    gSP2Triangles(POLY_XLU_DISP++, 0, 1, 2, 0, 1, 3, 2, 0);

    CLOSE_DISPS(gPlayState->state.gfxCtx);
}

void RandoItems_DrawAny(int32_t randoItem, Actor* actor) {
    if (gPlayState == nullptr || randoItem <= RI_UNKNOWN) {
        return;
    }
    Rando::DrawItem(static_cast<RandoItemId>(randoItem), RC_UNKNOWN, actor);
}
