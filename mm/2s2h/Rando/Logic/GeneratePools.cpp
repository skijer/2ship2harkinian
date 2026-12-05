#include "2s2h/ModApi/ProgressiveItems/ProgressiveItems.h"
#include "Logic.h"
#include "EnemyDropLogic.h"
#include "Rando/MiscBehavior/ClockShuffle.h"
#include "2s2h/ModApi/ActorRegistry/EnemySouls.h"
#include "2s2h/ModApi/RandoItems/RandoItems.h"
#include <libultraship/bridge/consolevariablebridge.h>

extern "C" {
#include "variables.h"
#include "ShipUtils.h"
}

namespace Rando {

namespace Logic {

namespace {

constexpr int ScarceHearts = 12;

// Health, tokens, fairies and maps already come in the amounts the checks or the options set.
bool IsCopiedByPlentiful(RandoItemId item) {
    if (item == RI_TRIFORCE_PIECE || item == RI_SKELETON_KEY || StaticData::IsSong(item)) {
        return false;
    }
    switch (StaticData::Items[item].randoItemType) {
        case RITYPE_BOSS_KEY:
        case RITYPE_SMALL_KEY:
        case RITYPE_MASK:
        case RITYPE_MAJOR:
            return true;
        case RITYPE_LESSER: {
            const ItemId vanillaItem = (ItemId)StaticData::Items[item].itemId;
            return vanillaItem != ITEM_TINGLE_MAP && vanillaItem != ITEM_DUNGEON_MAP && vanillaItem != ITEM_COMPASS;
        }
        default:
            return false;
    }
}

std::vector<RandoItemId> ListPlentifulCopies(const std::vector<RandoItemId>& itemPool) {
    std::set<RandoItemId> seen;
    std::vector<RandoItemId> copies;
    for (RandoItemId item : itemPool) {
        if (seen.insert(item).second && IsCopiedByPlentiful(item)) {
            copies.push_back(item);
        }
    }
    return copies;
}

void RemoveCopies(std::vector<RandoItemId>& itemPool, RandoItemId item, size_t count) {
    for (; count > 0; count--) {
        const auto found = std::find(itemPool.begin(), itemPool.end(), item);
        if (found == itemPool.end()) {
            return;
        }
        itemPool.erase(found);
    }
}

void MakePoolScarce(const RandoSaveInfo& saveInfo, std::vector<RandoItemId>& itemPool) {
    for (RandoItemId item :
         { RI_PROGRESSIVE_BOW, RI_PROGRESSIVE_BOMB_BAG, RI_PROGRESSIVE_MAGIC, RI_PROGRESSIVE_SWORD }) {
        RemoveCopies(itemPool, item, 1);
    }
    std::erase(itemPool, RI_DOUBLE_DEFENSE);
    std::erase(itemPool, RI_HEART_CONTAINER);
    const int missingHearts = std::max(0, ScarceHearts - (int)saveInfo.randoSaveOptions[RO_STARTING_HEALTH]);
    const size_t pieces = std::count(itemPool.begin(), itemPool.end(), RI_HEART_PIECE);
    const size_t keptPieces = std::min<size_t>(pieces, missingHearts * 4);
    RemoveCopies(itemPool, RI_HEART_PIECE, pieces - keptPieces);
}

// Extra copies only take room that junk would: a pool with few checks keeps every item it needs.
void AddFittingCopies(const std::vector<RandoCheckId>& checkPool, std::vector<RandoItemId>& itemPool,
                      std::vector<RandoItemId>& extraCopies) {
    const size_t needed = std::count_if(itemPool.begin(), itemPool.end(), [](RandoItemId item) {
        return StaticData::Items[item].randoItemType != RITYPE_JUNK;
    });
    const size_t room = checkPool.size() > needed ? checkPool.size() - needed : 0;
    for (size_t i = 0; i < extraCopies.size(); i++) {
        std::swap(extraCopies[i], extraCopies[Ship_Random(0, extraCopies.size())]);
    }
    extraCopies.resize(std::min(room, extraCopies.size()));
    itemPool.insert(itemPool.end(), extraCopies.begin(), extraCopies.end());
}

} // namespace

void GeneratePools(RandoSaveInfo& saveInfo, std::vector<RandoCheckId>& checkPool, std::vector<RandoItemId>& itemPool) {
    std::vector<RandoItemId> startingItems = Rando::GetStartingItemsFromSave(saveInfo);
    std::vector<RandoItemId> computedStartingItems = Rando::GetComputedStartingItems(saveInfo);
    startingItems.insert(startingItems.end(), computedStartingItems.begin(), computedStartingItems.end());

    std::vector<RandoCheckId> excludedChecks = Rando::GetExcludedChecksFromConfig();

    std::set<RandoCheckId> vanillaSkulltulas;
    if (saveInfo.randoSaveOptions[RO_SHUFFLE_GOLD_SKULLTULAS] == RO_GENERIC_YES) {
        std::map<SceneId, std::vector<RandoCheckId>> skulltulasByScene;
        for (auto& [randoCheckId, randoStaticCheck] : Rando::StaticData::Checks) {
            if (randoStaticCheck.randoCheckType == RCTYPE_SKULL_TOKEN) {
                skulltulasByScene[randoStaticCheck.sceneId].push_back(randoCheckId);
            }
        }

        size_t shuffledCount = saveInfo.randoSaveOptions[RO_SKULLTULA_SHUFFLED];
        for (auto& [sceneId, sceneSkulltulas] : skulltulasByScene) {
            if (shuffledCount >= sceneSkulltulas.size()) {
                continue;
            }

            for (size_t i = 0; i < sceneSkulltulas.size(); i++) {
                std::swap(sceneSkulltulas[i], sceneSkulltulas[Ship_Random(0, sceneSkulltulas.size())]);
            }
            vanillaSkulltulas.insert(sceneSkulltulas.begin() + shuffledCount, sceneSkulltulas.end());
        }
    }

    // First loop through all regions and add checks/items to the pool
    for (auto& [randoRegionId, randoRegion] : Rando::Logic::Regions) {
        for (auto& [randoCheckId, _] : randoRegion.checks) {
            if (DungeonRegistry_AddCheckToPool(saveInfo, randoCheckId, checkPool, itemPool)) {
                continue;
            }
            auto& randoStaticCheck = Rando::StaticData::Checks[randoCheckId];

            // Initialize the check with it's vanilla item
            if (randoStaticCheck.randoCheckId != RC_UNKNOWN) {
                DungeonRegistry_SaveCheck(saveInfo, randoCheckId).randoItemId = randoStaticCheck.randoItemId;
            }

            // Skip checks that are already in the pool
            if (std::find(checkPool.begin(), checkPool.end(), randoCheckId) != checkPool.end()) {
                continue;
            }

            // TODO: We may never shuffle these 2 pots, leaving this decision for later
            if (randoStaticCheck.sceneId == SCENE_LAST_BS) {
                continue;
            }

            if (randoStaticCheck.randoCheckType == RCTYPE_SKULL_TOKEN) {
                if (saveInfo.randoSaveOptions[RO_SHUFFLE_GOLD_SKULLTULAS] == RO_GENERIC_NO) {
                    continue;
                }

                if (vanillaSkulltulas.contains(randoCheckId)) {
                    DungeonRegistry_SaveCheck(saveInfo, randoCheckId).shuffled = true;
                    continue;
                }
            }

            if (randoStaticCheck.randoCheckType == RCTYPE_OWL &&
                saveInfo.randoSaveOptions[RO_SHUFFLE_OWL_STATUES] == RO_GENERIC_NO) {
                continue;
            }

            if (randoStaticCheck.randoCheckType == RCTYPE_POT &&
                saveInfo.randoSaveOptions[RO_SHUFFLE_POT_DROPS] == RO_GENERIC_NO) {
                continue;
            }

            if (randoStaticCheck.randoCheckType == RCTYPE_CRATE &&
                saveInfo.randoSaveOptions[RO_SHUFFLE_CRATE_DROPS] == RO_GENERIC_NO) {
                continue;
            }

            if (randoStaticCheck.randoCheckType == RCTYPE_BARREL &&
                saveInfo.randoSaveOptions[RO_SHUFFLE_BARREL_DROPS] == RO_GENERIC_NO) {
                continue;
            }

            if (randoStaticCheck.randoCheckType == RCTYPE_GRASS &&
                saveInfo.randoSaveOptions[RO_SHUFFLE_GRASS_DROPS] == RO_GENERIC_NO) {
                continue;
            }

            if (randoStaticCheck.randoCheckType == RCTYPE_BEEHIVE &&
                saveInfo.randoSaveOptions[RO_SHUFFLE_HIVE_DROPS] == RO_GENERIC_NO) {
                continue;
            }

            if (randoStaticCheck.randoCheckType == RCTYPE_TREE &&
                saveInfo.randoSaveOptions[RO_SHUFFLE_TREE_DROPS] == RO_GENERIC_NO) {
                continue;
            }

            if (randoStaticCheck.randoCheckType == RCTYPE_BUTTERFLY &&
                saveInfo.randoSaveOptions[RO_SHUFFLE_BUTTERFLIES] == RO_GENERIC_NO) {
                continue;
            }

            if (randoStaticCheck.randoCheckType == RCTYPE_FREESTANDING &&
                saveInfo.randoSaveOptions[RO_SHUFFLE_FREESTANDING_ITEMS] == RO_GENERIC_NO) {
                continue;
            }

            if (randoStaticCheck.randoCheckType == RCTYPE_SNOWBALL &&
                saveInfo.randoSaveOptions[RO_SHUFFLE_SNOWBALL_DROPS] == RO_GENERIC_NO) {
                continue;
            }

            if (randoStaticCheck.randoCheckType == RCTYPE_FROG &&
                saveInfo.randoSaveOptions[RO_SHUFFLE_FROGS] == RO_GENERIC_NO) {
                continue;
            }

            if (randoStaticCheck.randoCheckType == RCTYPE_REMAINS &&
                saveInfo.randoSaveOptions[RO_SHUFFLE_BOSS_REMAINS] == RO_GENERIC_NO) {
                continue;
            }

            if (randoStaticCheck.randoCheckType == RCTYPE_COW &&
                saveInfo.randoSaveOptions[RO_SHUFFLE_COWS] == RO_GENERIC_NO) {
                continue;
            }

            if (randoStaticCheck.randoCheckType == RCTYPE_ENEMY_DROP &&
                (saveInfo.randoSaveOptions[RO_SHUFFLE_ENEMY_DROPS] == RO_GENERIC_NO ||
                 !Rando::Logic::IsEnemyDropEarnable(randoCheckId))) {
                continue;
            }

            if (randoStaticCheck.randoCheckType == RCTYPE_WONDER_ITEM &&
                saveInfo.randoSaveOptions[RO_SHUFFLE_WONDER_ITEMS] == RO_GENERIC_NO) {
                continue;
            }

            if (randoStaticCheck.randoCheckType == RCTYPE_TINGLE_SHOP &&
                saveInfo.randoSaveOptions[RO_SHUFFLE_TINGLE_SHOPS] == RO_GENERIC_NO) {
                continue;
            } else {
                int price = Ship_Random(0, 200);
                DungeonRegistry_SaveCheck(saveInfo, randoCheckId).price = price;
            }

            if (randoStaticCheck.randoCheckType == RCTYPE_SHOP) {
                // We always want shuffle RC_CURIOSITY_SHOP_SPECIAL_ITEM, RC_BOMB_SHOP_ITEM_03 &
                // RC_BOMB_SHOP_ITEM_04_OR_CURIOSITY_SHOP_ITEM
                if (saveInfo.randoSaveOptions[RO_SHUFFLE_SHOPS] == RO_GENERIC_NO &&
                    randoCheckId != RC_CURIOSITY_SHOP_SPECIAL_ITEM && randoCheckId != RC_BOMB_SHOP_ITEM_03 &&
                    randoCheckId != RC_BOMB_SHOP_ITEM_04_OR_CURIOSITY_SHOP_ITEM) {
                    continue;
                } else {
                    // We may come up with a better solution for this in the future, but for now we choose a
                    // random price ahead of time, logic will account for whatever price we choose
                    int price = Ship_Random(0, 200);
                    DungeonRegistry_SaveCheck(saveInfo, randoCheckId).price = price;
                }
            }

            // Excluded checks are always left out of the check pool, but what happens to them depends on what their
            // vanilla item is worth. A check whose vanilla item is junk (grass, pots, snowballs...) has nothing worth
            // preserving, so it stays unshuffled and behaves exactly like it does in vanilla, and its item never enters
            // the item pool. Every other check keeps its item in the pool and is marked as skipped with junk in its
            // place. That leaves an inbalance in the pools that will get sorted automatically if there is enough space.
            if (saveInfo.randoSaveOptions[RO_LOGIC] != RO_LOGIC_VANILLA) {
                if (std::binary_search(excludedChecks.begin(), excludedChecks.end(), randoCheckId)) {
                    if (Rando::StaticData::Items[randoStaticCheck.randoItemId].randoItemType != RITYPE_JUNK) {
                        itemPool.push_back(randoStaticCheck.randoItemId);

                        DungeonRegistry_SaveCheck(saveInfo, randoCheckId).shuffled = true;
                        DungeonRegistry_SaveCheck(saveInfo, randoCheckId).randoItemId = RI_JUNK;
                        DungeonRegistry_SaveCheck(saveInfo, randoCheckId).skipped = true;
                    }
                    continue;
                }
            }

            checkPool.emplace_back(randoCheckId);
            itemPool.push_back(randoStaticCheck.randoItemId);
        }
    }

    DungeonRegistry_AdjustPool(itemPool);

    // Add sword and shield to the pool because they don't have a vanilla location, if you are starting with
    // them they will be removed from the pool in the next step
    itemPool.push_back(RI_PROGRESSIVE_SWORD);
    itemPool.push_back(RI_SHIELD_HERO);

    // Add other items that don't have a vanilla location like Sun's Song or Song of Double Time

    // Boss Souls
    if (saveInfo.randoSaveOptions[RO_SHUFFLE_BOSS_SOULS] == RO_GENERIC_YES) {
        for (int i = RI_SOUL_BOSS_GOHT; i <= RI_SOUL_BOSS_TWINMOLD; i++) {
            if (i != RI_SOUL_BOSS_MAJORA) {
                itemPool.push_back((RandoItemId)i);
            }
        }
    }
    if (IsMajoraSoulShuffled(saveInfo)) {
        itemPool.push_back(RI_SOUL_BOSS_MAJORA);
    }

    // Enemy Souls
    if (saveInfo.randoSaveOptions[RO_SHUFFLE_ENEMY_SOULS] == RO_GENERIC_YES) {
        for (const NativeEnemySoul& soul : GetNativeEnemySouls()) {
            if (EnemyRandomizer::IsSoulInPool(soul.key)) {
                itemPool.push_back(soul.randoItemId);
            }
        }
    }

    // Shuffle Time
    if (saveInfo.randoSaveOptions[RO_CLOCK_SHUFFLE] == RO_GENERIC_YES) {
        auto clockShuffleMode = saveInfo.randoSaveOptions[RO_CLOCK_SHUFFLE_PROGRESSIVE];

        if (clockShuffleMode == RO_CLOCK_SHUFFLE_RANDOM) {
            itemPool.push_back(RI_TIME_DAY_1);
            itemPool.push_back(RI_TIME_NIGHT_1);
            itemPool.push_back(RI_TIME_DAY_2);
            itemPool.push_back(RI_TIME_NIGHT_2);
            itemPool.push_back(RI_TIME_DAY_3);
            itemPool.push_back(RI_TIME_NIGHT_3);
        } else {
            for (int i = 0; i < ClockItems::HALF_COUNT; ++i) {
                itemPool.push_back(RI_TIME_PROGRESSIVE);
            }
        }
    }

    // Abilities
    if (saveInfo.randoSaveOptions[RO_SHUFFLE_SWIM] == RO_GENERIC_YES) {
        itemPool.push_back(RI_ABILITY_SWIM);
    }

    // Ocarina Buttons
    if (saveInfo.randoSaveOptions[RO_SHUFFLE_OCARINA_BUTTONS] == RO_GENERIC_YES) {
        for (int i = RI_OCARINA_BUTTON_A; i <= RI_OCARINA_BUTTON_C_UP; i++) {
            itemPool.push_back((RandoItemId)i);
        }
    }

    // Songs
    if (saveInfo.randoSaveOptions[RO_SHUFFLE_SONG_SUN] == RO_GENERIC_YES) {
        itemPool.push_back(RI_SONG_SUN);
    }
    if (saveInfo.randoSaveOptions[RO_SHUFFLE_SONG_DOUBLE_TIME] == RO_GENERIC_YES) {
        itemPool.push_back(RI_SONG_DOUBLE_TIME);
    }
    if (saveInfo.randoSaveOptions[RO_SHUFFLE_SONG_INVERTED_TIME] == RO_GENERIC_YES) {
        itemPool.push_back(RI_SONG_INVERTED_TIME);
    }
    if (saveInfo.randoSaveOptions[RO_SHUFFLE_SONG_SARIA] == RO_GENERIC_YES) {
        itemPool.push_back(RI_SONG_SARIA);
    }

    // Tycoon's Wallet
    if (saveInfo.randoSaveOptions[RO_SHUFFLE_TYCOON_WALLET] == RO_GENERIC_YES) {
        itemPool.push_back(RI_PROGRESSIVE_WALLET);
    }

    // Shuffle Triforce Pieces into the Pool
    if (saveInfo.randoSaveOptions[RO_SHUFFLE_TRIFORCE_PIECES] == RO_GENERIC_YES) {
        int piecesToShuffle = saveInfo.randoSaveOptions[RO_TRIFORCE_PIECES_MAX];
        while (piecesToShuffle) {
            itemPool.push_back(RI_TRIFORCE_PIECE);
            piecesToShuffle--;
        }
    }

    // Shuffle the Skeleton Key into the Pool, unless starting with small keys
    if (saveInfo.randoSaveOptions[RO_SHUFFLE_SKELETON_KEY] == RO_GENERIC_YES &&
        saveInfo.randoSaveOptions[RO_PLACEMENT_SMALL_KEYS] != RO_DUNGEON_ITEM_START_WITH) {
        itemPool.push_back(RI_SKELETON_KEY);
    }

    // Remove extra stray fairies from the pool.
    std::map<RandoItemId, int> removeAbleItemsInPool = {
        { RI_STONE_TOWER_STRAY_FAIRY, 0 },
        { RI_GREAT_BAY_STRAY_FAIRY, 0 },
        { RI_SNOWHEAD_STRAY_FAIRY, 0 },
        { RI_WOODFALL_STRAY_FAIRY, 0 },
    };
    for (RandoItemId itemId : itemPool) {
        if (removeAbleItemsInPool.find(itemId) != removeAbleItemsInPool.end()) {
            removeAbleItemsInPool[itemId]++;
        }
    }
    for (auto& [itemId, count] : removeAbleItemsInPool) {
        int max = 0;
        switch (itemId) {
            case RI_STONE_TOWER_STRAY_FAIRY:
            case RI_GREAT_BAY_STRAY_FAIRY:
            case RI_SNOWHEAD_STRAY_FAIRY:
            case RI_WOODFALL_STRAY_FAIRY:
                max = saveInfo.randoSaveOptions[RO_STRAY_FAIRIES_MAX];
                break;
            default:
                break;
        }

        while (count > max) {
            auto it = std::find(itemPool.begin(), itemPool.end(), itemId);
            if (it != itemPool.end()) {
                itemPool.erase(it);
                count--;
            } else {
                break;
            }
        }
    }

    // Remove starting items from the pool (but only one per entry in startingItems)
    for (RandoItemId startingItem : startingItems) {
        auto it = std::find(itemPool.begin(), itemPool.end(), startingItem);
        if (it != itemPool.end()) {
            itemPool.erase(it);
        }
    }

    // Adjust Heart Pieces based on starting health
    if (saveInfo.randoSaveOptions[RO_STARTING_HEALTH] < 3) {
        // Add up to 8 Heart Pieces
        int piecesToAdd = 4 * (3 - saveInfo.randoSaveOptions[RO_STARTING_HEALTH]);
        while (piecesToAdd) {
            itemPool.emplace_back(RI_HEART_PIECE);
            piecesToAdd--;
        }
    } else if (saveInfo.randoSaveOptions[RO_STARTING_HEALTH] > 3) {
        // Remove up to 52 Heart Pieces
        int piecesToRemove = 4 * (saveInfo.randoSaveOptions[RO_STARTING_HEALTH] - 3);
        while (piecesToRemove) {
            auto it = std::find(itemPool.begin(), itemPool.end(), RI_HEART_PIECE);
            if (it != itemPool.end()) {
                itemPool.erase(it);
            } else {
                break;
            }
            piecesToRemove--;
        }
    }

    std::vector<RandoItemId> extraCopies;
    if (saveInfo.randoSaveOptions[RO_PLENTIFUL_ITEMS] == RO_ITEM_POOL_PLENTIFUL) {
        extraCopies = ListPlentifulCopies(itemPool);
    } else if (saveInfo.randoSaveOptions[RO_PLENTIFUL_ITEMS] == RO_ITEM_POOL_SCARCE) {
        MakePoolScarce(saveInfo, itemPool);
    }

    // Traps
    if (saveInfo.randoSaveOptions[RO_SHUFFLE_TRAPS] == RO_GENERIC_YES) {
        int trapsToShuffle = saveInfo.randoSaveOptions[RO_TRAP_AMOUNT];
        while (trapsToShuffle) {
            itemPool.push_back(RI_TRAP);
            trapsToShuffle--;
        }
    }

    RandoItems_AddToPool(saveInfo, itemPool, extraCopies);
    EnemySouls_AddToPool(saveInfo, itemPool, extraCopies);
    std::erase_if(itemPool, [](RandoItemId item) { return EnemyRandomizer::IsCustomSoulItemExcluded(item); });
    std::erase_if(extraCopies, [](RandoItemId item) { return EnemyRandomizer::IsCustomSoulItemExcluded(item); });
    AddFittingCopies(checkPool, itemPool, extraCopies);
    ProgressiveItems_ConfigurePool(itemPool);
    PlaceVanillaDungeonItems(saveInfo, checkPool, itemPool);
}

} // namespace Logic

} // namespace Rando
