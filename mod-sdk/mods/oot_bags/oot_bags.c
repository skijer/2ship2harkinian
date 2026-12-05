
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "z64items.h"
#include "z64logic.h"

#include "functions.h"
#include "macros.h"
#include "variables.h"
#include "2s2h/Rando/Types.h"
#include "2s2h/ModApi/RandoInfCustom/RandoInfCustom.h"

#define CHILD_WALLET_OPTION "oot.shuffle_child_wallet"
#define STICK_BAG_OPTION "oot.shuffle_deku_stick_bag"
#define NUT_BAG_OPTION "oot.shuffle_deku_nut_bag"
#define BOMBCHU_BAG_OPTION "oot.bombchu_bag"
#define INFINITE_OPTION "oot.infinite_upgrades"
#define CHILD_WALLET_KEY "nei.bag.child_wallet"
#define STICK_BAG_KEY "nei.bag.deku_sticks"
#define NUT_BAG_KEY "nei.bag.deku_nuts"
#define BOMBCHU_BAG_KEY "nei.bag.bombchus"
#define BOMBCHU_BAG_30_KEY "nei.bag.bombchus_30"
#define BOMBCHU_BAG_50_KEY "nei.bag.bombchus_50"
#define STICK_BAG_20_KEY "nei.bag.deku_sticks_20"
#define STICK_BAG_30_KEY "nei.bag.deku_sticks_30"
#define NUT_BAG_30_KEY "nei.bag.deku_nuts_30"
#define NUT_BAG_40_KEY "nei.bag.deku_nuts_40"
#define STICK_PICKUP "nei.progressive.deku_sticks"
#define NUT_PICKUP "nei.progressive.deku_nuts"
#define BOMBCHU_PICKUP "nei.progressive.bombchus"
#define CHAIN_LEVELS 2
#define BOMBCHU_BAGS_PROGRESSIVE 2

static const char* const sRequiredHooks[] = { "ShouldItemGive",    "OnCustomItemReceive",    "OnLoadFile",
                                              "OnGameFrameUpdate", "OnResolveCustomGetItem", "OnActorDestroy" };
static const S2HModRequirements sRequirements = { sizeof(S2HModRequirements), sRequiredHooks,
                                                  ARRAY_COUNT(sRequiredHooks) };

static const S2HModApi* sApi;

static void DrawChainModel(PlayState* play, u32 chain);
static bool HasChainModel(u32 chain);
static s32 FindChainOfBag(const char* key);
static void FillChainBag(u32 chain);

static bool IsRandoSave(void) {
    return gSaveContext.save.shipSaveInfo.saveType == SAVETYPE_RANDO;
}

static bool IsOptionOn(const char* key) {
    return sApi->GetRandoOption(key) != 0;
}

static bool Owns(const char* key) {
    if (RandoInfCustom_IsLogicSimulation()) {
        return Z64Logic_HasKey(key);
    }
    return sApi->IsCustomItemOwned(key);
}

static bool IsLocked(const char* option, const char* bag) {
    return IsRandoSave() && IsOptionOn(option) && !Owns(bag);
}

static bool IsRupee(u8 item) {
    return item >= ITEM_RUPEE_GREEN && item <= ITEM_RUPEE_HUGE;
}

static bool IsDekuStick(u8 item) {
    return item == ITEM_DEKU_STICK || item == ITEM_DEKU_STICKS_5 || item == ITEM_DEKU_STICKS_10;
}

static bool IsDekuNut(u8 item) {
    return item == ITEM_DEKU_NUT || item == ITEM_DEKU_NUTS_5 || item == ITEM_DEKU_NUTS_10;
}

static bool IsBombchu(u8 item) {
    return item == ITEM_BOMBCHU || (item >= ITEM_BOMBCHUS_20 && item <= ITEM_BOMBCHUS_5);
}

static s16 BombchuCapacity(void) {
    if (sApi->IsCustomItemOwned(BOMBCHU_BAG_50_KEY)) {
        return 50;
    }
    return sApi->IsCustomItemOwned(BOMBCHU_BAG_30_KEY) ? 30 : 0;
}

static bool GiveBombchusPastBombBag(u8 item) {
    static const s16 sRefills[] = { 20, 10, 1, 5 };
    const s16 capacity = BombchuCapacity();
    if (capacity == 0 || RandoInfCustom_IsLogicSimulation()) {
        return false;
    }
    const bool isFirst = INV_CONTENT(ITEM_BOMBCHU) != ITEM_BOMBCHU;
    const s16 refill = item == ITEM_BOMBCHU ? 10 : sRefills[item - ITEM_BOMBCHUS_20];
    INV_CONTENT(ITEM_BOMBCHU) = ITEM_BOMBCHU;
    AMMO(ITEM_BOMBCHU) = MIN((isFirst ? 0 : AMMO(ITEM_BOMBCHU)) + refill, capacity);
    return true;
}

static void RefuseWithoutBag(u8 item, bool* should) {
    if ((IsRupee(item) && IsLocked(CHILD_WALLET_OPTION, CHILD_WALLET_KEY)) ||
        (IsDekuStick(item) && IsLocked(STICK_BAG_OPTION, STICK_BAG_KEY)) ||
        (IsDekuNut(item) && IsLocked(NUT_BAG_OPTION, NUT_BAG_KEY)) ||
        (IsBombchu(item) && IsLocked(BOMBCHU_BAG_OPTION, BOMBCHU_BAG_KEY))) {
        *should = false;
        return;
    }
    if (*should && IsBombchu(item) && GiveBombchusPastBombBag(item)) {
        *should = false;
    }
}

static void ReceiveBag(const char* key) {
    const s32 chain = FindChainOfBag(key);
    if (chain >= 0) {
        FillChainBag(chain);
    }
}

static void EmptyMissingBags(s32 fileNum) {
    if (IsLocked(STICK_BAG_OPTION, STICK_BAG_KEY)) {
        Inventory_ChangeUpgrade(UPG_DEKU_STICKS, 0);
    }
    if (IsLocked(NUT_BAG_OPTION, NUT_BAG_KEY)) {
        Inventory_ChangeUpgrade(UPG_DEKU_NUTS, 0);
    }
}

typedef struct {
    const char* key;
    const char* name;
    const char* icon;
    s16 pickupDrawId;
    ItemId item;
    s16 upgrade;
} InfiniteUpgrade;

#define OOT_ICON(name) "__OTR__textures/oot_icon_item_static/gItemIcon" name "Tex"
#define OOT_MAGIC_JAR_ICON "__OTR__textures/oot_item_icons/gItemIconMagicJarBigTex"

static const InfiniteUpgrade sInfiniteUpgrades[] = {
    { "nei.infinite.quiver", "Infinite Quiver", OOT_ICON("Quiver50"), GID_QUIVER_50, ITEM_BOW, UPG_QUIVER },
    { "nei.infinite.bomb_bag", "Infinite Bomb Bag", OOT_ICON("BombBag40"), GID_BOMB_BAG_40, ITEM_BOMB, UPG_BOMB_BAG },
    { "nei.infinite.bombchus", "Infinite Bombchus", OOT_ICON("Bombchu"), GID_BOMBCHU, ITEM_BOMBCHU, UPG_BOMB_BAG },
    { "nei.infinite.deku_sticks", "Infinite Deku Sticks", OOT_ICON("DekuStick"), GID_DEKU_STICK, ITEM_DEKU_STICK,
      UPG_DEKU_STICKS },
    { "nei.infinite.deku_nuts", "Infinite Deku Nuts", OOT_ICON("DekuNut"), GID_DEKU_NUTS, ITEM_DEKU_NUT,
      UPG_DEKU_NUTS },
};

#define INFINITE_WALLET_KEY "nei.infinite.wallet"
#define INFINITE_MAGIC_KEY "nei.infinite.magic"

static void KeepInfiniteUpgradesFull(void) {
    if (!IsRandoSave() || gPlayState == NULL) {
        return;
    }
    for (u32 i = 0; i < ARRAY_COUNT(sInfiniteUpgrades); i++) {
        const InfiniteUpgrade* upgrade = &sInfiniteUpgrades[i];
        if (sApi->IsCustomItemOwned(upgrade->key) && INV_CONTENT(upgrade->item) == upgrade->item) {
            const s16 biggerBombchuBag = upgrade->item == ITEM_BOMBCHU ? BombchuCapacity() : 0;
            AMMO(upgrade->item) = biggerBombchuBag != 0 ? biggerBombchuBag : CUR_CAPACITY(upgrade->upgrade);
        }
    }
    if (sApi->IsCustomItemOwned(INFINITE_WALLET_KEY)) {
        gSaveContext.save.saveInfo.playerData.rupees = CUR_CAPACITY(UPG_WALLET);
    }
    if (sApi->IsCustomItemOwned(INFINITE_MAGIC_KEY) && gSaveContext.save.saveInfo.playerData.isMagicAcquired) {
        gSaveContext.save.saveInfo.playerData.magic = gSaveContext.magicCapacity;
    }
}

static void EmptyWalletlessPurse(void) {
    if (gPlayState == NULL || !IsLocked(CHILD_WALLET_OPTION, CHILD_WALLET_KEY)) {
        return;
    }
    gSaveContext.save.saveInfo.playerData.rupees = 0;
    gSaveContext.rupeeAccumulator = 0;
}

static void UpdateEachFrame(void) {
    EmptyWalletlessPurse();
    KeepInfiniteUpgradesFull();
}

static bool HasChildWalletInLogic(void* userData) {
    return !IsOptionOn(CHILD_WALLET_OPTION) || Z64Logic_HasKey(CHILD_WALLET_KEY);
}

static const int32_t sPaidChecks[] = {
    RC_CLOCK_TOWN_EAST_SHOOTING_GALLERY_HIGH_SCORE,
    RC_CLOCK_TOWN_EAST_SHOOTING_GALLERY_PERFECT_SCORE,
    RC_CLOCK_TOWN_EAST_TREASURE_CHEST_GAME_DEKU,
    RC_CLOCK_TOWN_EAST_TREASURE_CHEST_GAME_GORON,
    RC_CLOCK_TOWN_EAST_TREASURE_CHEST_GAME_HUMAN,
    RC_CLOCK_TOWN_EAST_TREASURE_CHEST_GAME_ZORA,
    RC_CLOCK_TOWN_WEST_BANK_ADULTS_WALLET,
    RC_CLOCK_TOWN_WEST_BANK_INTEREST,
    RC_CLOCK_TOWN_WEST_BANK_PIECE_OF_HEART,
    RC_CLOCK_TOWN_WEST_LOTTERY,
    RC_DEKU_PLAYGROUND_ALL_DAYS,
    RC_DEKU_PLAYGROUND_ANY_DAY,
    RC_DOGGY_RACETRACK_PIECE_OF_HEART,
    RC_GORMAN_MILK_PURCHASE,
    RC_GORON_VILLAGE_SCRUB_BOMB_BAG,
    RC_IKANA_CANYON_SCRUB_POTION_REFILL,
    RC_MILK_BAR_PURCHASE_CHATEAU,
    RC_MILK_BAR_PURCHASE_MILK,
    RC_SOUTHERN_SWAMP_SCRUB_BEANS,
    RC_SWAMP_SHOOTING_GALLERY_HIGH_SCORE,
    RC_SWAMP_SHOOTING_GALLERY_PERFECT_SCORE,
    RC_SWORDSMAN_SCHOOL_PIECE_OF_HEART,
    RC_ZORA_HALL_SCRUB_POTION_REFILL,
};

static void RequireChildWallet(const char* name, const S2HLogicSelector* selector) {
    S2HLogicRule rule = { sizeof(S2HLogicRule) };
    rule.name = name;
    rule.effect = S2H_LOGIC_REQUIRE;
    rule.condition = HasChildWalletInLogic;
    rule.include = selector;
    rule.includeCount = 1;
    sApi->RegisterLogicRule(&rule);
}

static void RegisterWalletRules(void) {
    S2HLogicSelector shops = Z64Logic_SelectAny();
    shops.targets = S2H_LOGIC_TARGET_LOCATIONS;
    shops.checkType = RCTYPE_SHOP;
    RequireChildWallet("oot_bags.child_wallet_shops", &shops);

    S2HLogicSelector tingle = shops;
    tingle.checkType = RCTYPE_TINGLE_SHOP;
    RequireChildWallet("oot_bags.child_wallet_tingle", &tingle);

    S2HLogicSelector paid = Z64Logic_SelectAny();
    paid.targets = S2H_LOGIC_TARGET_LOCATIONS;
    paid.checks = sPaidChecks;
    paid.checkCount = ARRAY_COUNT(sPaidChecks);
    RequireChildWallet("oot_bags.child_wallet_paid", &paid);
}

typedef struct {
    const char* key;
    const char* name;
    const char* icon;
    s16 pickupDrawId;
    const char* text;
    const char* poolOption;
    uint32_t flags;
} BagItem;

// MM's own draw fills the segments its models branch into: the nut's bare display list runs whatever segment 8 held.
static void DrawBagPickup(PlayState* play, S2HGetItemEntry* entry) {
    if (entry->drawItemId > 0 && HasChainModel(entry->drawItemId - 1)) {
        DrawChainModel(play, entry->drawItemId - 1);
        return;
    }
    GetItem_Draw(play, entry->gid);
}

// The Bombchu Bag is pooled in Single and Progressive mode alike, so it matches every mode but None.
static bool RegisterBagItem(const BagItem* bag) {
    static S2HCustomItemRandomizer pools[16];
    static uint32_t registered;
    if (registered >= ARRAY_COUNT(pools)) {
        return false;
    }
    const bool isPooledUnlessNone = strcmp(bag->poolOption, BOMBCHU_BAG_OPTION) == 0;
    S2HCustomItemRandomizer* pool = &pools[registered++];
    *pool = (S2HCustomItemRandomizer){ .structSize = sizeof(S2HCustomItemRandomizer),
                                       .flags = bag->flags,
                                       .type = S2H_CUSTOM_ITEM_TYPE_ITEM,
                                       .poolCount = 1,
                                       .logicKey = bag->key,
                                       .hintKey = bag->key,
                                       .poolModeOption = bag->poolOption,
                                       .poolModeValue = isPooledUnlessNone ? 0 : 1,
                                       .poolModeInvert = isPooledUnlessNone };

    S2HCustomItemDefinition definition = Z64Items_Define(bag->key, bag->icon, NULL);
    definition.presentationFlags = S2H_ITEM_HIDE_FROM_KALEIDO;
    definition.displayName = bag->name;
    Z64Items_SetTextbox(&definition, bag->text);
    definition.getItemEntry.gid = bag->pickupDrawId;
    definition.getItemEntry.drawItemId = FindChainOfBag(bag->key) + 1;
    definition.getItemEntry.drawFunc = DrawBagPickup;
    Z64Items_SetLogic(&definition, pool);
    return Z64Items_Register(sApi, &definition);
}

// Each chain's pickup carries Plentiful's extra copy, so the bag that opens it does not.
static const BagItem sBags[] = {
    { CHILD_WALLET_KEY, "Child Wallet", OOT_ICON("AdultsWallet"), GID_WALLET_ADULT,
      "You got a %rChild Wallet%w!&Now you can carry rupees.", CHILD_WALLET_OPTION,
      S2H_CUSTOM_ITEM_RANDO_ADVANCEMENT | S2H_CUSTOM_ITEM_RANDO_NO_EXTRA_COPY },
    { STICK_BAG_KEY, "Deku Stick Bag", OOT_ICON("DekuStick"), GID_DEKU_STICK,
      "You got a %rDeku Stick Bag%w!&Now you can carry Deku Sticks.", STICK_BAG_OPTION,
      S2H_CUSTOM_ITEM_RANDO_ADVANCEMENT | S2H_CUSTOM_ITEM_RANDO_NO_EXTRA_COPY },
    { NUT_BAG_KEY, "Deku Nut Bag", OOT_ICON("DekuNut"), GID_DEKU_NUTS,
      "You got a %rDeku Nut Bag%w!&Now you can carry Deku Nuts.", NUT_BAG_OPTION,
      S2H_CUSTOM_ITEM_RANDO_ADVANCEMENT | S2H_CUSTOM_ITEM_RANDO_NO_EXTRA_COPY },
    { BOMBCHU_BAG_KEY, "Bombchu Bag", OOT_ICON("Bombchu"), GID_BOMBCHU,
      "You got a %rBombchu Bag%w!&Now you can carry Bombchus.", BOMBCHU_BAG_OPTION,
      S2H_CUSTOM_ITEM_RANDO_ADVANCEMENT | S2H_CUSTOM_ITEM_RANDO_NO_EXTRA_COPY },
};

static void RegisterInfiniteUpgrades(void) {
    static char texts[ARRAY_COUNT(sInfiniteUpgrades)][96];
    for (u32 i = 0; i < ARRAY_COUNT(sInfiniteUpgrades); i++) {
        const InfiniteUpgrade* upgrade = &sInfiniteUpgrades[i];
        snprintf(texts[i], sizeof(texts[i]), "You got the %%r%s%%w!&It never runs out.", upgrade->name);
        const BagItem item = { upgrade->key,
                               upgrade->name,
                               upgrade->icon,
                               upgrade->pickupDrawId,
                               texts[i],
                               INFINITE_OPTION,
                               S2H_CUSTOM_ITEM_RANDO_NO_EXTRA_COPY };
        RegisterBagItem(&item);
    }
    const BagItem wallet = { INFINITE_WALLET_KEY,
                             "Infinite Wallet",
                             OOT_ICON("GiantsWallet"),
                             GID_WALLET_GIANT,
                             "You got the %rInfinite Wallet%w!&It never runs out.",
                             INFINITE_OPTION,
                             S2H_CUSTOM_ITEM_RANDO_NO_EXTRA_COPY };
    const BagItem magic = { INFINITE_MAGIC_KEY,
                            "Infinite Magic",
                            OOT_MAGIC_JAR_ICON,
                            GID_MAGIC_JAR_BIG,
                            "You got %rInfinite Magic%w!&It never runs out.",
                            INFINITE_OPTION,
                            S2H_CUSTOM_ITEM_RANDO_NO_EXTRA_COPY };
    RegisterBagItem(&wallet);
    RegisterBagItem(&magic);
}

typedef struct {
    const char* chain;
    const char* bag;
    const char* pickup;
    const char* pickupName;
    const char* option;
    const char* levels[CHAIN_LEVELS];
    s16 upgrade;
    ItemId item;
    const char* model;
} BagChain;

enum { CHAIN_STICKS, CHAIN_NUTS, CHAIN_BOMBCHUS, CHAIN_COUNT };

static const BagChain sChains[CHAIN_COUNT] = {
    [CHAIN_STICKS] = { "nei.chain.deku_sticks",
                       STICK_BAG_KEY,
                       STICK_PICKUP,
                       "Progressive Deku Stick Capacity",
                       STICK_BAG_OPTION,
                       { STICK_BAG_20_KEY, STICK_BAG_30_KEY },
                       UPG_DEKU_STICKS,
                       ITEM_DEKU_STICK,
                       "__OTR__objects/object_nei_stickbag/gGiStickBagDL" },
    [CHAIN_NUTS] = { "nei.chain.deku_nuts",
                     NUT_BAG_KEY,
                     NUT_PICKUP,
                     "Progressive Deku Nut Capacity",
                     NUT_BAG_OPTION,
                     { NUT_BAG_30_KEY, NUT_BAG_40_KEY },
                     UPG_DEKU_NUTS,
                     ITEM_DEKU_NUT,
                     "__OTR__objects/object_nei_nutbag/gGiNutBagDL" },
    [CHAIN_BOMBCHUS] = { "nei.chain.bombchus",
                         BOMBCHU_BAG_KEY,
                         BOMBCHU_PICKUP,
                         "Progressive Bombchu Bag",
                         BOMBCHU_BAG_OPTION,
                         { BOMBCHU_BAG_30_KEY, BOMBCHU_BAG_50_KEY },
                         -1,
                         ITEM_BOMBCHU,
                         "__OTR__objects/object_nei_bombchubag/gBombchuBagBodyDL" },
};

static const char sBombchuMaskDL[] = "__OTR__objects/object_nei_bombchubag/gBombchuBagMaskDL";
static Actor* sHeldPickup;
static const char* sHeldStage;

static bool HasChainModel(u32 chain) {
    return chain < CHAIN_COUNT && sApi->HasResource(sChains[chain].model);
}

static void DrawChainModel(PlayState* play, u32 chain) {
    GraphicsContext* gfx = play->state.gfxCtx;
    const u32 frames = play->state.frames * 6;

    OPEN_DISPS(gfx);
    Gfx_SetupDL26_Opa(gfx);
    MATRIX_FINALIZE_AND_LOAD(POLY_OPA_DISP++, gfx);
    if (chain == CHAIN_NUTS) {
        gSPSegment(POLY_OPA_DISP++, 0x08,
                   (uintptr_t)Gfx_TwoTexScroll(gfx, 0, frames, frames, 32, 32, 1, frames, frames, 32, 32));
    }
    if (chain == CHAIN_BOMBCHUS) {
        gDPSetEnvColor(POLY_OPA_DISP++, 0, 100, 150, 255);
        gSPDisplayList(POLY_OPA_DISP++, (Gfx*)sBombchuMaskDL);
        gDPSetEnvColor(POLY_OPA_DISP++, 180, 130, 50, 255);
    }
    gSPDisplayList(POLY_OPA_DISP++, (Gfx*)sChains[chain].model);
    CLOSE_DISPS(gfx);
}

static s32 FindChainOfPickup(const char* key) {
    for (s32 chain = 0; chain < CHAIN_COUNT; chain++) {
        if (strcmp(key, sChains[chain].pickup) == 0) {
            return chain;
        }
    }
    return -1;
}

static s32 FindChainOfBag(const char* key) {
    for (s32 chain = 0; chain < CHAIN_COUNT; chain++) {
        if (strcmp(key, sChains[chain].bag) == 0) {
            return chain;
        }
    }
    return -1;
}

static u16 ReadChain(u32 chain) {
    if (RandoInfCustom_IsLogicSimulation()) {
        return 0;
    }
    for (u16 level = CHAIN_LEVELS; level > 0; level--) {
        if (sApi->IsCustomItemOwned(sChains[chain].levels[level - 1])) {
            return level;
        }
    }
    return 0;
}

// A capacity found before its bag waits in the owned keys; the bag then opens at that capacity.
static void FillChainBag(u32 chain) {
    const BagChain* bag = &sChains[chain];
    if (IsLocked(bag->option, bag->bag)) {
        return;
    }
    INV_CONTENT(bag->item) = bag->item;
    if (bag->upgrade < 0) {
        const s16 capacity = BombchuCapacity();
        AMMO(bag->item) = MAX(AMMO(bag->item), capacity > 0 ? capacity : CUR_CAPACITY(UPG_BOMB_BAG));
        return;
    }
    Inventory_ChangeUpgrade(bag->upgrade, 1 + ReadChain(chain));
    AMMO(bag->item) = MAX(AMMO(bag->item), CUR_CAPACITY(bag->upgrade));
}

static void ApplyChain(u32 chain, u16 level) {
    if (RandoInfCustom_IsLogicSimulation() || level == 0) {
        return;
    }
    for (u16 i = 0; i < CHAIN_LEVELS; i++) {
        sApi->SetCustomItemOwned(sChains[chain].levels[i], level > i);
    }
    FillChainBag(chain);
}

static u16 ReadSticks(const SaveContext* save) {
    return ReadChain(CHAIN_STICKS);
}

static u16 ReadNuts(const SaveContext* save) {
    return ReadChain(CHAIN_NUTS);
}

static u16 ReadBombchus(const SaveContext* save) {
    return ReadChain(CHAIN_BOMBCHUS);
}

static void ApplySticks(SaveContext* save, u16 level) {
    ApplyChain(CHAIN_STICKS, level);
}

static void ApplyNuts(SaveContext* save, u16 level) {
    ApplyChain(CHAIN_NUTS, level);
}

static void ApplyBombchus(SaveContext* save, u16 level) {
    ApplyChain(CHAIN_BOMBCHUS, level);
}

static void ResolveChainPickup(Actor* actor, PlayState* play, S2HGetItemEntry* entry, const char** key) {
    if (key == NULL || *key == NULL || FindChainOfPickup(*key) < 0 || !S2H_MOD_API_HAS(sApi, GetNextProgressiveItem)) {
        return;
    }
    const bool isHeld = actor != NULL && actor->parent != NULL;
    const char* next =
        isHeld && actor == sHeldPickup ? sHeldStage : sApi->GetNextProgressiveItem(*key, S2H_RANDO_INF_SAVE);
    const S2HCustomItemDefinition* stage = next != NULL ? sApi->FindCustomItem(next) : NULL;
    if (stage == NULL) {
        return;
    }
    if (isHeld) {
        sHeldPickup = actor;
        sHeldStage = next;
    }
    *key = next;
    if (entry != NULL) {
        *entry = stage->getItemEntry;
    }
}

static void ForgetHeldPickup(Actor* actor) {
    if (actor == sHeldPickup) {
        sHeldPickup = NULL;
        sHeldStage = NULL;
    }
}

static void RegisterChainItem(const BagItem* item, u32 chain, const S2HCustomItemRandomizer* pool) {
    S2HCustomItemDefinition definition = Z64Items_Define(item->key, item->icon, NULL);
    definition.presentationFlags = S2H_ITEM_HIDE_FROM_KALEIDO | S2H_ITEM_HIDE_FROM_SAVE_EDITOR;
    definition.displayName = item->name;
    Z64Items_SetTextbox(&definition, item->text);
    definition.getItemEntry.gid = item->pickupDrawId;
    definition.getItemEntry.drawItemId = chain + 1;
    definition.getItemEntry.drawFunc = DrawBagPickup;
    if (pool != NULL) {
        Z64Items_SetLogic(&definition, pool);
    }
    Z64Items_Register(sApi, &definition);
}

static void RegisterChainLevels(void) {
    static const BagItem sLevels[CHAIN_COUNT][CHAIN_LEVELS] = {
        { { STICK_BAG_20_KEY, "Deku Stick Capacity (20)", OOT_ICON("DekuStick"), GID_DEKU_STICK,
            "You got a %rBigger Deku Stick Bag%w!&Now you can carry 20 Deku Sticks." },
          { STICK_BAG_30_KEY, "Deku Stick Capacity (30)", OOT_ICON("DekuStick"), GID_DEKU_STICK,
            "You got the %rBiggest Deku Stick Bag%w!&Now you can carry 30 Deku Sticks." } },
        { { NUT_BAG_30_KEY, "Deku Nut Capacity (30)", OOT_ICON("DekuNut"), GID_DEKU_NUTS,
            "You got a %rBigger Deku Nut Bag%w!&Now you can carry 30 Deku Nuts." },
          { NUT_BAG_40_KEY, "Deku Nut Capacity (40)", OOT_ICON("DekuNut"), GID_DEKU_NUTS,
            "You got the %rBiggest Deku Nut Bag%w!&Now you can carry 40 Deku Nuts." } },
        { { BOMBCHU_BAG_30_KEY, "Big Bombchu Bag", OOT_ICON("Bombchu"), GID_BOMBCHU,
            "You got a %rBig Bombchu Bag%w!&Now you can carry 30 Bombchus." },
          { BOMBCHU_BAG_50_KEY, "Biggest Bombchu Bag", OOT_ICON("Bombchu"), GID_BOMBCHU,
            "You got the %rBiggest Bombchu Bag%w!&Now you can carry 50 Bombchus." } },
    };
    for (u32 chain = 0; chain < CHAIN_COUNT; chain++) {
        for (u32 level = 0; level < CHAIN_LEVELS; level++) {
            RegisterChainItem(&sLevels[chain][level], chain, NULL);
        }
    }
}

static void RegisterBagChains(void) {
    static const S2HProgressiveLevel levels[CHAIN_COUNT][CHAIN_LEVELS] = {
        { { STICK_BAG_20_KEY }, { STICK_BAG_30_KEY } },
        { { NUT_BAG_30_KEY }, { NUT_BAG_40_KEY } },
        { { BOMBCHU_BAG_30_KEY }, { BOMBCHU_BAG_50_KEY } },
    };
    static const S2HProgressiveReadLevel reads[CHAIN_COUNT] = { ReadSticks, ReadNuts, ReadBombchus };
    static const S2HProgressiveApplyLevel applies[CHAIN_COUNT] = { ApplySticks, ApplyNuts, ApplyBombchus };
    static const s16 drawIds[CHAIN_COUNT] = { GID_DEKU_STICK, GID_DEKU_NUTS, GID_BOMBCHU };
    static S2HCustomItemRandomizer pools[CHAIN_COUNT];

    RegisterChainLevels();
    for (u32 chain = 0; chain < CHAIN_COUNT; chain++) {
        const BagChain* bag = &sChains[chain];
        const bool isBombchu = chain == CHAIN_BOMBCHUS;
        pools[chain] =
            (S2HCustomItemRandomizer){ .structSize = sizeof(S2HCustomItemRandomizer),
                                       .flags = S2H_CUSTOM_ITEM_RANDO_ADVANCEMENT | S2H_CUSTOM_ITEM_RANDO_PROGRESSIVE |
                                                S2H_CUSTOM_ITEM_RANDO_SCARCE_DROP,
                                       .type = S2H_CUSTOM_ITEM_TYPE_ITEM,
                                       .poolCount = CHAIN_LEVELS,
                                       .logicKey = bag->pickup,
                                       .hintKey = bag->pickup,
                                       .poolModeOption = isBombchu ? BOMBCHU_BAG_OPTION : NULL,
                                       .poolModeValue = BOMBCHU_BAGS_PROGRESSIVE };
        const BagItem pickup = { bag->pickup, bag->pickupName, NULL, drawIds[chain] };
        RegisterChainItem(&pickup, chain, &pools[chain]);
        const S2HProgressiveChain definition = {
            .structSize = sizeof(S2HProgressiveChain),
            .key = bag->chain,
            .pickupKey = bag->pickup,
            .levels = levels[chain],
            .levelCount = CHAIN_LEVELS,
            .firstLevel = 1,
            .readLevel = reads[chain],
            .applyLevel = applies[chain],
        };
        sApi->RegisterProgressiveChain(&definition);
    }
}

static const char* const sOffOn[] = { "Off", "On" };
static const char* const sBombchuBagModes[] = { "None", "Single Bag", "Progressive Bags" };

static const S2HModRandoOption sOptions[] = {
    { sizeof(S2HModRandoOption), CHILD_WALLET_OPTION, "Shuffle Child Wallet",
      "Link cannot carry rupees until the Child Wallet is found.", sOffOn, 2, 0, S2H_MOD_RANDO_WIDGET_COMBOBOX },
    { sizeof(S2HModRandoOption), STICK_BAG_OPTION, "Shuffle Deku Stick Bag",
      "Link cannot carry Deku Sticks until the Deku Stick Bag is found.", sOffOn, 2, 0, S2H_MOD_RANDO_WIDGET_COMBOBOX },
    { sizeof(S2HModRandoOption), NUT_BAG_OPTION, "Shuffle Deku Nut Bag",
      "Link cannot carry Deku Nuts until the Deku Nut Bag is found.", sOffOn, 2, 0, S2H_MOD_RANDO_WIDGET_COMBOBOX },
    { sizeof(S2HModRandoOption), BOMBCHU_BAG_OPTION, "Bombchu Bag",
      "Link cannot carry Bombchus until the Bombchu Bag is found. Progressive Bags adds the 30 and 50 bags.",
      sBombchuBagModes, ARRAY_COUNT(sBombchuBagModes), 0, S2H_MOD_RANDO_WIDGET_COMBOBOX },
    { sizeof(S2HModRandoOption), INFINITE_OPTION, "Infinite Upgrades",
      "Adds an upgrade past each maximum that keeps that ammo, the wallet or magic always full.", sOffOn, 2, 0,
      S2H_MOD_RANDO_WIDGET_COMBOBOX },
};

S2H_MOD_EXPORT void ModSetApi(const S2HModApi* api) {
    sApi = api;
}

S2H_MOD_EXPORT const S2HModRequirements* ModGetRequirements(void) {
    return &sRequirements;
}

S2H_MOD_EXPORT void ModInit(void) {
    if (!S2H_MOD_API_HAS(sApi, RegisterRandoOption) || !S2H_MOD_API_HAS(sApi, RegisterLogicRule) ||
        !Z64Logic_Init(sApi)) {
        fprintf(stderr, "[oot_bags] The host lacks the randomizer API; the mod stays off\n");
        return;
    }
    for (u32 i = 0; i < ARRAY_COUNT(sOptions); i++) {
        sApi->RegisterRandoOption(&sOptions[i]);
    }
    for (u32 i = 0; i < ARRAY_COUNT(sBags); i++) {
        RegisterBagItem(&sBags[i]);
    }
    RegisterInfiniteUpgrades();
    RegisterBagChains();
    RegisterWalletRules();
    S2H_REGISTER_HOOK(sApi, ShouldItemGive, RefuseWithoutBag);
    S2H_REGISTER_HOOK(sApi, OnCustomItemReceive, ReceiveBag);
    S2H_REGISTER_HOOK(sApi, OnLoadFile, EmptyMissingBags);
    S2H_REGISTER_HOOK(sApi, OnGameFrameUpdate, UpdateEachFrame);
    S2H_REGISTER_HOOK(sApi, OnResolveCustomGetItem, ResolveChainPickup);
    S2H_REGISTER_HOOK(sApi, OnActorDestroy, ForgetHeldPickup);
}
