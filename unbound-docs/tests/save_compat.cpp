// The conversions expect their includer to have declared the colour and actor types first.
extern "C" {
#include "color.h"
#include "z64actor.h"
}
#include "2s2h/BenJsonConversions.hpp"
#include <cstring>
#include <iostream>
#include <stdexcept>

static void Require(bool condition, const char* message) {
    if (!condition) { throw std::runtime_error(message); }
}

static bool sIsHosted = false;

extern "C" {
char gGitCommitHash[] = "8a7b6c5";
bool FleetGame_IsHosted(void) {
    return sIsHosted;
}
}

static bool LoadsRandoSaveFromOtherBuild(bool isHosted) {
    sIsHosted = isHosted;
    ShipSaveInfo older = {};
    older.saveType = SAVETYPE_RANDO;
    std::memcpy(older.commitHash, "d669077", sizeof(older.commitHash));
    older.rando.finalSeed = 2785951136u;
    const json saved = older;
    try {
        return saved.get<ShipSaveInfo>().rando.finalSeed == older.rando.finalSeed;
    } catch (const std::exception&) {
        return false;
    }
}

static void RequireRandoSavesSurviveFleetUpdates() {
    Require(LoadsRandoSaveFromOtherBuild(true), "Fleet lost an MM randomizer save after a game update");
    Require(!LoadsRandoSaveFromOtherBuild(false), "standalone 2Ship loaded a randomizer save from another build");
}

static RandoSaveInfo MakePlayedRandoSave() {
    RandoSaveInfo played = {};
    played.finalSeed = 2785951136u;
    played.randoInf[0] = 0x8001;
    played.randoSaveChecks[1].randoItemId = RI_NONE;
    played.randoSaveChecks[1].obtained = true;
    played.randoSaveChecks[1].shuffled = true;
    played.randoSaveChecks[1].price = 40;
    played.randoSaveOptions[0] = 3;
    played.randoStartingItems[0] = 12;
    played.sariaPriorityItems[0] = 7;
    played.foundTriforcePieces = 4;
    return played;
}

static bool HasPlayedProgress(const RandoSaveInfo& loaded) {
    const RandoSaveCheck& check = loaded.randoSaveChecks[1];
    return loaded.finalSeed == 2785951136u && loaded.randoInf[0] == 0x8001 && check.randoItemId == RI_NONE &&
           check.obtained && check.shuffled && loaded.randoSaveOptions[0] == 3 && loaded.randoStartingItems[0] == 12 &&
           loaded.sariaPriorityItems[0] == 7 && loaded.foundTriforcePieces == 4;
}

// A release that adds checks, flags or options makes every array of an existing save one or more entries short.
static void RequireRandoSavesSurviveAddedChecks() {
    json older = MakePlayedRandoSave();
    for (const char* grown : { "randoSaveChecks", "randoInf", "randoEvents", "randoSaveOptions", "randoStartingItems",
                               "sariaPriorityItems" }) {
        older[grown].erase(older[grown].end() - 1);
    }
    older["randoSaveChecks"][1].erase("price");
    older.erase("sariaHintsAvailable");
    older.erase("sariaPriorityItems");
    const auto loaded = older.get<RandoSaveInfo>();
    Require(HasPlayedProgress(json(MakePlayedRandoSave()).get<RandoSaveInfo>()), "randomizer save roundtrip failed");
    Require(loaded.finalSeed == 2785951136u && loaded.randoSaveChecks[1].obtained && loaded.randoInf[0] == 0x8001 &&
                loaded.randoStartingItems[0] == 12 && loaded.randoSaveChecks[1].price == 0,
            "an older randomizer save lost its progress");
    const RandoSaveCheck& added = loaded.randoSaveChecks[RC_MAX - 1];
    Require(added.randoItemId == RI_UNKNOWN && !added.obtained && !added.shuffled && !added.eligible,
            "a check added after the save was not left untouched");
    Require(loaded.randoSaveOptions[RO_MAX - 1] == 0 && loaded.sariaHintsAvailable == 0 &&
                loaded.sariaPriorityItems[0] == 0,
            "data added after the save did not start empty");
}

static void RequireRandoSavesIgnoreLaterData() {
    json newer = MakePlayedRandoSave();
    newer["randoSaveChecks"].push_back(newer["randoSaveChecks"][1]);
    newer["randoSaveChecks"][1]["addedByALaterBuild"] = true;
    newer["randoInf"].push_back(65535);
    newer["randoSaveOptions"].push_back(9);
    newer["addedByALaterBuild"] = { 1, 2, 3 };
    Require(HasPlayedProgress(newer.get<RandoSaveInfo>()), "data from a later build cost a randomizer save");
}

int main() {
    try {
        Inventory source = {};
        for (size_t i = 0; i < 10; i++) { source.dungeonKeys[i] = (s8)i; }
        source.defenseHearts = 7;
        json original = source;
        Inventory roundtrip = original.get<Inventory>();
        Require(roundtrip.dungeonKeys[9] == 9 && roundtrip.defenseHearts == 7, "new inventory save roundtrip failed");
        original["dungeonKeys"].erase(original["dungeonKeys"].end() - 1);
        Inventory legacy = original.get<Inventory>();
        for (size_t i = 0; i < 9; i++) { Require(legacy.dungeonKeys[i] == i, "legacy dungeon key changed"); }
        Require(legacy.dungeonKeys[9] == -1 && legacy.defenseHearts == 7, "legacy inventory field alignment failed");
        original["dungeonKeys"].push_back(42);
        original["dungeonKeys"].push_back(99);
        Inventory future = original.get<Inventory>();
        Require(future.dungeonKeys[9] == 42 && future.defenseHearts == 7, "extra inventory fields were not bounded");
        RandoSaveInfo randomizer = {};
        for (size_t i = 0; i < 10; i++) { randomizer.foundDungeonKeys[i] = (s8)i; }
        randomizer.finalSeed = 123456;
        json seed = randomizer;
        seed["foundDungeonKeys"].erase(seed["foundDungeonKeys"].end() - 1);
        const auto loaded = seed.get<RandoSaveInfo>();
        Require(loaded.finalSeed == 123456 && loaded.foundDungeonKeys[8] == 8 && loaded.foundDungeonKeys[9] == -1,
                "legacy randomizer save failed");
        RequireRandoSavesSurviveFleetUpdates();
        RequireRandoSavesSurviveAddedChecks();
        RequireRandoSavesIgnoreLaterData();
        std::cout << "Inventory roundtrip, nine-slot legacy saves, extra-slot bounds, randomizer compatibility, "
                     "randomizer saves across Fleet game updates, added checks and later data passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
