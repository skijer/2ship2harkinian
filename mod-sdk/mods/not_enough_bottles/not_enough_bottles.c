
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "z64items.h"
#include <libultraship/bridge/consolevariablebridge.h>
#include "soh/Enhancements/randomizer/randomizerEnums.h"

#include "align_asset_macro.h"
#include "functions.h"
#include "macros.h"
#include "regs.h"
#include "objects/gameplay_keep/gameplay_keep.h"
#include "overlays/actors/ovl_En_Elf/z_en_elf.h"
#include "objects/oot_object_link_boy/object_link_boy.h"
#include "objects/oot_object_link_child/object_link_child.h"
#include "objects/object_gi_bottle/object_gi_bottle.h"
#include "variables.h"
#include "textures/oot_item_name_static/item_name_static.h"
#include "z64oot_names.h"
#include "2s2h/Rando/Types.h"

#define NEB_MOD_NAME "not_enough_bottles"
#define NEB_SAVE_FIELD "custom_bottles"
#define NEB_LEGACY_SAVE_FIELD "bottles"
#define NEB_NET_KEY "nei.net"
#define NEB_BOTTOMLESS_KEY "nei.bottomless_bottle"

#define NEB_EXTRA_COUNT 4
#define NEB_BOTTOMLESS NEB_EXTRA_COUNT
#define NEB_BOTTLE_COUNT (NEB_EXTRA_COUNT + 1)
#define NEB_NONE (-1)
#define NEB_VANILLA_COUNT 4
#define NEB_NATIVE_OVERFLOW_EXTRAS 2
#define NEB_BUTTON_COUNT 9
#define NEB_CONTENT_COUNT (ITEM_OBABA_DRINK - ITEM_BOTTLE + 1)
#define NEB_DIGIT_SIZE 8
#define NEB_DIGIT_GAP 6
#define NEB_CATCH_RANGE 90.0f
#define NEB_CATCH_FIRST_FRAME 2
#define NEB_CATCH_LAST_FRAME 6
#define NEB_NET_GIVE_SCALE 0.65f
#define NEB_NET_HELD_ROT_X (-5.0f)
#define NEB_NET_HELD_ROT_Y (-169.0f)
#define NEB_NET_HELD_ROT_Z 64.0f
#define NEB_NET_HELD_OFFSET_X 3.2f
#define NEB_NET_HELD_OFFSET_Y 4.3f
#define NEB_NET_HELD_OFFSET_Z (-1.0f)
#define NEB_NET_HELD_SCALE 0.49f
#define NEB_DEFAULT_USES 1
#define NEB_LEGACY_WHEEL_SIZE 4
#define NEB_LEGACY_BOTTLE_COUNT 8
#define NEB_LEGACY_EMPTY 0xFF

typedef struct {
    uint8_t content[NEB_BOTTLE_COUNT];
    uint8_t bottomlessUses;
    uint16_t hotWaterFrames[NEB_BOTTLE_COUNT];
} NebSave;

typedef struct {
    uint8_t bottles[NEB_LEGACY_BOTTLE_COUNT];
    uint8_t active[2];
    uint8_t bottomlessContent;
    uint8_t bottomlessUses;
} NebLegacySave;

typedef struct {
    int8_t slot;
    int8_t bottle;
    uint8_t original;
    uint8_t lent;
} NebLoan;

typedef struct {
    uint8_t item;
    uint8_t uses;
} NebContentUses;

typedef struct {
    int16_t actorId;
    uint8_t item;
} NebCatch;

typedef struct {
    int16_t x;
    int16_t y;
} NebButtonPos;

static const char* const sBottleKeys[NEB_BOTTLE_COUNT] = { "nei.bottle_5", "nei.bottle_6", "nei.bottle_7",
                                                           "nei.bottle_8", NEB_BOTTOMLESS_KEY };
static const uint8_t sExtraCells[NEB_EXTRA_COUNT] = { SLOT_BOTTLE_1, SLOT_BOTTLE_2, SLOT_BOTTLE_3, SLOT_BOTTLE_4 };
static const int32_t sExtraPriorities[NEB_EXTRA_COUNT] = { -1, -1, -1, -1 };

static const ALIGN_ASSET(2) char sNetIconTex[] = "__OTR__textures/icon_item_custom/gItemIconNetTex";
static const ALIGN_ASSET(2) char sNetNameTex[] = "__OTR__textures/item_name_custom/gNetNameTex";
static const ALIGN_ASSET(2) char sNetXluDL[] = "__OTR__objects/object_nei_net/g_net_xlu_dl";
static const ALIGN_ASSET(2) char sNetDL[] = "__OTR__objects/object_nei_net/g_net_dl";
static const ALIGN_ASSET(2) char sBottomlessIconTex[] = "__OTR__textures/icon_item_custom/gItemIconBottomlessBottleTex";
static const ALIGN_ASSET(2) char sBottomlessNameTex[] = "__OTR__textures/item_name_custom/gBottomlessBottleNameTex";
static const ALIGN_ASSET(2) char sSwingAnim[] = "__OTR__objects/oot_gameplay_keep/gPlayerAnim_link_bottle_bug_miss";
static const ALIGN_ASSET(2) char sSwingWaterAnim[] =
    "__OTR__objects/oot_gameplay_keep/gPlayerAnim_link_bottle_fish_miss";

static const char* const sContentNames[NEB_CONTENT_COUNT] = {
    "__OTR__item_name_static/gItemNameEmptyBottleENGTex",    "__OTR__item_name_static/gItemNameRedPotionENGTex",
    "__OTR__item_name_static/gItemNameGreenPotionENGTex",    "__OTR__item_name_static/gItemNameBluePotionENGTex",
    "__OTR__item_name_static/gItemNameFairyENGTex",          "__OTR__item_name_static/gItemNameDekuPrincessENGTex",
    "__OTR__item_name_static/gItemNameFullMilkENGTex",       "__OTR__item_name_static/gItemNameHalfMilkENGTex",
    "__OTR__item_name_static/gItemNameFishENGTex",           "__OTR__item_name_static/gItemNameBugENGTex",
    "__OTR__item_name_static/gItemNameBlueFireENGTex",       "__OTR__item_name_static/gItemNamePoeENGTex",
    "__OTR__item_name_static/gItemNameBigPoeENGTex",         "__OTR__item_name_static/gItemNameSpringWaterENGTex",
    "__OTR__item_name_static/gItemNameHotSpringWaterENGTex", "__OTR__item_name_static/gItemNameZoraEggENGTex",
    "__OTR__item_name_static/gItemNameGoldDustENGTex",       "__OTR__item_name_static/gItemNameMagicalMushroomENGTex",
    "__OTR__item_name_static/gItemNameSeaHorseENGTex",       "__OTR__item_name_static/gItemNameChateauRomaniENGTex",
    "__OTR__item_name_static/gItemNameHylianLoachJPNTex",    "__OTR__item_name_static/gItemNameObabasDrinkJPNTex",
};

static const NebContentUses sBottomlessUses[] = {
    { ITEM_POTION_RED, 5 }, { ITEM_POTION_GREEN, 5 }, { ITEM_POTION_BLUE, 5 }, { ITEM_MILK_BOTTLE, 5 },
    { ITEM_FISH, 6 },       { ITEM_BUG, 9 },          { ITEM_FAIRY, 3 },       { ITEM_BLUE_FIRE, 7 },
    { ITEM_POE, 3 },        { ITEM_BIG_POE, 3 },      { ITEM_CHATEAU, 5 },
};

static const NebCatch sNetCatch[] = {
    { ACTOR_EN_FISH, ITEM_FISH },
    { ACTOR_EN_INSECT, ITEM_BUG },
};

static const int16_t sEmptyBottleAskers[] = {
    ACTOR_EN_AKINDONUTS, ACTOR_EN_COW, ACTOR_EN_GK,   ACTOR_EN_GIRLA, ACTOR_EN_IN,
    ACTOR_EN_TAB,        ACTOR_EN_TRT, ACTOR_EN_TRT2, ACTOR_EN_TSN,
};
static const uint8_t sBeggarWants[] = { ITEM_BLUE_FIRE, ITEM_BUG, ITEM_FISH };

static const char* const sRequiredHooks[] = {
    "OnGameFrameUpdate",       "OnPlayerUpdate",       "OnPlayerResolveItemAction",
    "OnResolveItemGive",       "OnKaleidoResolveName", "OnInterfaceResolveButtonIcon",
    "OnKaleidoItemDraw",       "OnInterfaceDrawEnd",   "OnLoadFile",
    "ShouldActorUpdate",       "OnActorUpdate",        "OnPlayerFilterInput",
    "OnPlayerResolveLimbDraw", "OnPlayerPostLimbDraw"
};
static const SOHModRequirements sRequirements = { sizeof(SOHModRequirements), sRequiredHooks,
                                                  ARRAY_COUNT(sRequiredHooks) };

static const SOHModApi* sApi;
#define REMOTE_VISUAL_INTERVAL 5u

typedef struct {
    int16_t scene;
    uint8_t active;
    uint8_t adult;
    uint8_t flags[8];
    float values[12];
} RemoteVisualState;

static bool ReadRemoteVisual(Player* player, RemoteVisualState* visual);
static void InitRemoteVisuals(void);
static uint32_t CaptureRemoteLimbEnv(PlayState* play);
static void RestoreRemoteLimbEnv(PlayState* play, uint32_t color);
static NebSave sSave;

#define NEB_FOREIGN_RUTOS_LETTER 0xF0
#define NEB_FOREIGN_BASE ITEM_OBABA_DRINK
#define NEB_RUTOS_LETTER_KEY "fleet.bottle.ruto_letter"
#define NEB_RUTOS_LETTER_TOKEN "ruto_letter"
#define NEB_ZORA_EGG_MAX 7
#define NEB_MM_VANILLA_COUNT NEB_VANILLA_COUNT
static const ALIGN_ASSET(2) char sRutosLetterIcon[] =
    "__OTR__textures/oot_icon_item_static/gItemIconBottleRutosLetterTex";
static const ALIGN_ASSET(2) char sRutosLetterName[] = "__OTR__textures/oot_item_name_static/gRutosLetterItemNameENGTex";
static const char sTimeAndPlace[] = "Oak's words echoed...^There's a time and place for&everything! But not now.";
static bool sIsTimeAndPlaceSaid;
static uint8_t sForeignVanilla[NEB_MM_VANILLA_COUNT];

typedef struct {
    const char* token;
    uint8_t content;
} NebNative;

static const NebNative sNatives[] = {
    { "empty", ITEM_BOTTLE },
    { "red_potion", ITEM_POTION_RED },
    { "green_potion", ITEM_POTION_GREEN },
    { "blue_potion", ITEM_POTION_BLUE },
    { "fairy", ITEM_FAIRY },
    { "deku_princess", ITEM_DEKU_PRINCESS },
    { "milk", ITEM_MILK_BOTTLE },
    { "half_milk", ITEM_MILK_HALF },
    { "fish", ITEM_FISH },
    { "bugs", ITEM_BUG },
    { "blue_fire", ITEM_BLUE_FIRE },
    { "poe", ITEM_POE },
    { "big_poe", ITEM_BIG_POE },
    { "spring_water", ITEM_SPRING_WATER },
    { "hot_spring_water", ITEM_HOT_SPRING_WATER },
    { "zora_egg", ITEM_ZORA_EGG },
    { "gold_dust", ITEM_GOLD_DUST },
    { "mushroom", ITEM_MUSHROOM },
    { "seahorse", ITEM_SEAHORSE },
    { "chateau", ITEM_CHATEAU },
    { "hylian_loach", ITEM_HYLIAN_LOACH },
};

static void StoreForeignVanilla(void) {
    sApi->StorageSet(NEB_MOD_NAME, "foreign_vanilla", sForeignVanilla, sizeof(sForeignVanilla));
}

typedef struct {
    const char* key;
    uint8_t content;
    const char* text;
} NebSharedBottle;

static const NebSharedBottle sSharedBottles[] = {
    { "fleet.bottle.green_potion", ITEM_POTION_GREEN, "You got a %rBottle with Green Potion%w!" },
    { "fleet.bottle.blue_potion", ITEM_POTION_BLUE, "You got a %rBottle with Blue Potion%w!" },
    { "fleet.bottle.fairy", ITEM_FAIRY, "You got a %rBottle with a Fairy%w!" },
    { "fleet.bottle.fish", ITEM_FISH, "You got a %rBottle with a Fish%w!" },
    { "fleet.bottle.bugs", ITEM_BUG, "You got a %rBottle with Bugs%w!" },
    { "fleet.bottle.poe", ITEM_POE, "You got a %rBottle with a Poe%w!" },
    { "fleet.bottle.big_poe", ITEM_BIG_POE, "You got a %rBottle with a Big Poe%w!" },
    { "fleet.bottle.blue_fire", ITEM_BLUE_FIRE, "You got a %rBottle with Blue Fire%w!" },
};

static bool IsForeignContent(uint8_t content) {
    return content == NEB_FOREIGN_RUTOS_LETTER;
}

static bool HasRoomForZoraEgg(void);

static NebLoan sLoan = { NEB_NONE, NEB_NONE, ITEM_NONE, ITEM_NONE };
static int8_t sAcquiredBottle = NEB_NONE;
static uint16_t sButtonsToRestore;
static bool sIsCatchResolved;
static int sNetCaptureFrames;
static const char* sCatchMessage;

void Player_SetupAction(PlayState* play, Player* player, PlayerActionFunc actionFunc, s32 flags);
void Player_ZeroSpeedXZ(Player* player);
void Player_PlayVoiceSfx(Player* player, u16 sfxId);
void func_80839FFC(Player* player, PlayState* play);
PlayerItemAction Player_ItemToItemAction(Player* player, ItemId item);
GetItemEntry ItemTable_RetrieveEntry(s16 modIndex, s16 getItemID);
int16_t OTRGetRectDimensionFromRightEdge(float v);
float OTRGetDimensionFromRightEdge(float v);

static bool IsBottleContent(uint8_t item) {
    return item >= ITEM_BOTTLE && item <= ITEM_OBABA_DRINK;
}

static bool IsOwned(int8_t bottle) {
    return sApi->IsCustomItemOwned(sBottleKeys[bottle]);
}

static bool IsEmpty(int8_t bottle) {
    return sSave.content[bottle] == ITEM_BOTTLE;
}

static void StoreBottles(void) {
    sApi->StorageSet(NEB_MOD_NAME, NEB_SAVE_FIELD, &sSave, sizeof(sSave));
}

static int8_t BottleForKey(const char* key) {
    if (key == NULL) {
        return NEB_NONE;
    }
    for (int8_t bottle = 0; bottle < NEB_BOTTLE_COUNT; bottle++) {
        if (strcmp(key, sBottleKeys[bottle]) == 0) {
            return bottle;
        }
    }
    return NEB_NONE;
}

static uint8_t* BottleButtonItem(int32_t button) {
    static const uint8_t slots[] = { EQUIP_SLOT_D_RIGHT, EQUIP_SLOT_D_LEFT, EQUIP_SLOT_D_DOWN, EQUIP_SLOT_D_UP };
    if (button >= S2H_ITEM_BUTTON_DPAD_FIRST) {
        return &DPAD_BUTTON_ITEM_EQUIP(0, slots[button - S2H_ITEM_BUTTON_DPAD_FIRST]);
    }
    return &BUTTON_ITEM_EQUIP(button == EQUIP_SLOT_B ? CUR_FORM : 0, button);
}

static uint8_t* BottleButtonSlot(int32_t buttonMinusOne) {
    static const uint8_t slots[] = { EQUIP_SLOT_D_RIGHT, EQUIP_SLOT_D_LEFT, EQUIP_SLOT_D_DOWN, EQUIP_SLOT_D_UP };
    if (buttonMinusOne >= S2H_ITEM_BUTTON_DPAD_FIRST - 1) {
        return &DPAD_SLOT_EQUIP(0, slots[buttonMinusOne - (S2H_ITEM_BUTTON_DPAD_FIRST - 1)]);
    }
    return &C_SLOT_EQUIP(0, buttonMinusOne + 1);
}

static const uint16_t sHeldButtonMasks[NEB_BUTTON_COUNT] = {
    BTN_B, BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT, 0, BTN_DRIGHT, BTN_DLEFT, BTN_DDOWN, BTN_DUP,
};

static uint8_t GetItemButtonCount(void) {
    return CVarGetInteger("gEnhancements.Dpad.DpadEquips", 0) ? NEB_BUTTON_COUNT : S2H_ITEM_BUTTON_DPAD_FIRST - 1;
}

// The exchange prompt resolves the pressed item before it stores heldItemButton, so follow the press it acts on.
static int32_t GetActingItemButton(PlayState* play, Player* player) {
    if (Message_GetState(&play->msgCtx) != TEXT_STATE_PAUSE_MENU) {
        return player->heldItemButton;
    }
    const uint32_t pressed = CONTROLLER1(&play->state)->press.button;
    const uint8_t buttonCount = GetItemButtonCount();
    for (uint8_t button = EQUIP_SLOT_C_LEFT; button < buttonCount; button++) {
        if (sHeldButtonMasks[button] != 0 && CHECK_BTN_ALL(pressed, sHeldButtonMasks[button])) {
            return button;
        }
    }
    return player->heldItemButton;
}

static int8_t BottleOnButton(int32_t button) {
    if (button < 0 || button >= NEB_BUTTON_COUNT || button == 4 || (*BottleButtonItem(button)) != ITEM_CUSTOM) {
        return NEB_NONE;
    }
    return BottleForKey(sApi->GetEquippedCustomItem((uint8_t)button));
}

static void ShowContent(int8_t bottle) {
    const char* icon = IsForeignContent(sSave.content[bottle])       ? sRutosLetterIcon
                       : bottle == NEB_BOTTOMLESS && IsEmpty(bottle) ? sBottomlessIconTex
                                                                     : (const char*)gItemIcons[sSave.content[bottle]];

    CustomItemRegistry_SetIconPath(sBottleKeys[bottle], icon);
}

static uint8_t BottomlessUsesFor(uint8_t item) {
    for (uint8_t index = 0; index < ARRAY_COUNT(sBottomlessUses); index++) {
        if (sBottomlessUses[index].item == item) {
            return sBottomlessUses[index].uses;
        }
    }
    return NEB_DEFAULT_USES;
}

static void SetContent(int8_t bottle, uint8_t item) {
    const bool isBottomless = bottle == NEB_BOTTOMLESS;
    if (isBottomless && !IsEmpty(bottle) && (item == ITEM_BOTTLE || item == ITEM_MILK_HALF) &&
        sSave.bottomlessUses > 1) {
        sSave.bottomlessUses--;
    } else if (isBottomless && item == ITEM_ZORA_EGG && sSave.content[bottle] == ITEM_ZORA_EGG) {
        sSave.bottomlessUses = MIN(sSave.bottomlessUses + 1, NEB_ZORA_EGG_MAX);
    } else {
        sSave.content[bottle] = item;
        if (bottle == NEB_BOTTOMLESS) {
            sSave.bottomlessUses = item == ITEM_BOTTLE ? 0 : BottomlessUsesFor(item);
        }
    }
    if (sSave.content[bottle] == ITEM_HOT_SPRING_WATER) {
        if (!sSave.hotWaterFrames[bottle])
            sSave.hotWaterFrames[bottle] = 60 * 20;
    } else
        sSave.hotWaterFrames[bottle] = 0;
    StoreBottles();
    ShowContent(bottle);
}

static void Acquire(int8_t bottle, uint8_t content) {
    sApi->SetCustomItemOwned(sBottleKeys[bottle], true);
    sAcquiredBottle = NEB_NONE;
    SetContent(bottle, content);
}

static int8_t FindUnownedExtra(void) {
    for (int8_t bottle = 0; bottle < NEB_EXTRA_COUNT; bottle++) {
        if (!IsOwned(bottle)) {
            return bottle;
        }
    }
    return NEB_NONE;
}

static int8_t FindOwnedHolding(uint8_t content) {
    if (IsOwned(NEB_BOTTOMLESS) && sSave.content[NEB_BOTTOMLESS] == content) {
        return NEB_BOTTOMLESS;
    }
    for (int8_t bottle = 0; bottle < NEB_EXTRA_COUNT; bottle++) {
        if (IsOwned(bottle) && sSave.content[bottle] == content) {
            return bottle;
        }
    }
    return NEB_NONE;
}

static int8_t FindVanillaSlot(uint8_t content) {
    for (int8_t i = 0; i < NEB_VANILLA_COUNT; i++) {
        if (gSaveContext.save.saveInfo.inventory.items[SLOT_BOTTLE_1 + i] == content) {
            return (int8_t)(SLOT_BOTTLE_1 + i);
        }
    }
    return NEB_NONE;
}

static bool AddBottle(uint8_t content) {
    int8_t slot = FindVanillaSlot(ITEM_NONE);

    if (slot != NEB_NONE) {
        gSaveContext.save.saveInfo.inventory.items[slot] = content;
        return true;
    }
    int8_t bottle = FindUnownedExtra();

    if (bottle == NEB_NONE) {
        return false;
    }
    Acquire(bottle, content);
    return true;
}

static void NoteAcquiredBottle(const char* key) {
    sAcquiredBottle = BottleForKey(key);
}

static void ReceiveExtraBottle(const char* key) {
    const bool isDuplicate = sAcquiredBottle != BottleForKey(key);

    sAcquiredBottle = NEB_NONE;
    if (isDuplicate) {
        AddBottle(ITEM_BOTTLE);
    }
}

static void AddForeignBottle(uint8_t content) {
    int8_t bottle = FindUnownedExtra();
    if (bottle != NEB_NONE) {
        Acquire(bottle, content);
        return;
    }
    for (int8_t vanilla = 0; vanilla < NEB_MM_VANILLA_COUNT; vanilla++) {
        uint8_t* item = &gSaveContext.save.saveInfo.inventory.items[SLOT_BOTTLE_1 + vanilla];
        if (*item == ITEM_NONE) {
            *item = NEB_FOREIGN_BASE;
            sForeignVanilla[vanilla] = 1;
            StoreForeignVanilla();
            return;
        }
    }
}

static void ReceiveSharedBottle(const char* key) {
    if (strcmp(key, NEB_RUTOS_LETTER_KEY) == 0) {
        AddForeignBottle(NEB_FOREIGN_RUTOS_LETTER);
        return;
    }
    for (uint8_t i = 0; i < ARRAY_COUNT(sSharedBottles); i++) {
        if (strcmp(key, sSharedBottles[i].key) == 0) {
            AddBottle(sSharedBottles[i].content);
            return;
        }
    }
}

static bool FillChateauBottle(PlayState* play) {
    int8_t bottle = FindOwnedHolding(ITEM_BOTTLE);
    if (bottle != NEB_NONE) {
        SetContent(bottle, ITEM_CHATEAU);
        return true;
    }
    if (FindVanillaSlot(ITEM_BOTTLE) == NEB_NONE)
        return false;
    Item_Give(play, ITEM_CHATEAU);
    return true;
}

static bool HasEmptyBottle(void) {
    return FindVanillaSlot(ITEM_BOTTLE) != NEB_NONE || FindOwnedHolding(ITEM_BOTTLE) != NEB_NONE;
}

static void CatchBottleWrite(bool* should, va_list args) {
    int32_t button = va_arg(args, int32_t);
    int32_t item = va_arg(args, int32_t);
    int8_t bottle = BottleOnButton(button);

    if (bottle == NEB_NONE) {
        return;
    }
    // Vanilla's half-milk test read past the inventory for this button: redo it against the real content.
    if (sSave.content[bottle] == ITEM_MILK_BOTTLE && item == ITEM_BOTTLE) {
        item = ITEM_MILK_HALF;
    } else if (sSave.content[bottle] != ITEM_MILK_BOTTLE && item == ITEM_MILK_HALF) {
        item = ITEM_BOTTLE;
    }
    SetContent(bottle, (uint8_t)item);
    sButtonsToRestore |= 1 << button;
    *should = false;
}

void Player_Action_68(Player* player, PlayState* play);

// The bottle swing only scoops into a button that reads ITEM_BOTTLE, and an empty custom bottle reads ITEM_CUSTOM.
static void ShowEmptyBottleToSwing(bool* should, va_list args) {
    const int32_t slot = va_arg(args, int32_t);
    ItemId* item = va_arg(args, ItemId*);

    if (gPlayState == NULL || *item != ITEM_CUSTOM) {
        return;
    }
    Player* player = GET_PLAYER(gPlayState);
    if (player->actionFunc != Player_Action_68) {
        return;
    }
    const int32_t heldButton = player->heldItemButton;
    const int32_t heldSlot = IS_HELD_DPAD(heldButton) ? HELD_ITEM_TO_DPAD(heldButton) : heldButton;
    const int8_t bottle = BottleOnButton(heldButton);
    if (slot == heldSlot && bottle != NEB_NONE && IsEmpty(bottle)) {
        *item = ITEM_BOTTLE;
    }
}

static void RestoreButtons(void) {
    if (sButtonsToRestore == 0) {
        return;
    }
    for (uint8_t button = 0; button < NEB_BUTTON_COUNT; button++) {
        if (button != 4 && (sButtonsToRestore & (1 << button))) {
            (*BottleButtonItem(button)) = ITEM_CUSTOM;
        }
    }
    sButtonsToRestore = 0;
}

static int8_t VanillaBottleOnButton(int32_t button) {
    if (button < 1 || button >= NEB_BUTTON_COUNT || button == 4) {
        return NEB_NONE;
    }
    const int32_t index = *BottleButtonSlot(button - 1) - SLOT_BOTTLE_1;
    return index >= 0 && index < NEB_MM_VANILLA_COUNT ? (int8_t)index : NEB_NONE;
}

static bool IsForeignOnButton(int32_t button) {
    const int8_t bottle = BottleOnButton(button);
    if (bottle != NEB_NONE) {
        return IsForeignContent(sSave.content[bottle]);
    }
    const int8_t vanilla = VanillaBottleOnButton(button);
    return vanilla != NEB_NONE && sForeignVanilla[vanilla] != 0;
}

static void ResolveBottleAction(int32_t item, int8_t* itemAction) {
    if (gPlayState == NULL) {
        return;
    }
    Player* player = GET_PLAYER(gPlayState);
    const int32_t button = GetActingItemButton(gPlayState, player);
    if (IsForeignOnButton(button)) {
        const bool isTalking = player->talkActor != NULL || Message_GetState(&gPlayState->msgCtx) != TEXT_STATE_NONE;
        *itemAction = isTalking ? PLAYER_IA_NONE : PLAYER_IA_BOTTLE_BIG_POE;
        return;
    }
    const int8_t bottle = item == ITEM_CUSTOM ? BottleOnButton(button) : NEB_NONE;
    if (bottle != NEB_NONE) {
        *itemAction = Player_ItemToItemAction(player, sSave.content[bottle]);
    }
}

static void SayTimeAndPlace(Player* player) {
    if (gPlayState == NULL || player != GET_PLAYER(gPlayState)) {
        return;
    }
    const bool isShowingForeign =
        player->heldItemAction == PLAYER_IA_BOTTLE_BIG_POE && IsForeignOnButton(player->heldItemButton);
    if (!isShowingForeign) {
        sIsTimeAndPlaceSaid = false;
        return;
    }
    if (!sIsTimeAndPlaceSaid && Message_GetState(&gPlayState->msgCtx) == TEXT_STATE_NONE &&
        SOH_MOD_API_HAS(sApi, ShowTextbox)) {
        sIsTimeAndPlaceSaid = sApi->ShowTextbox(gPlayState, sTimeAndPlace, true);
    }
}

uint8_t KaleidoItemManager_GetVanillaSlot(uint8_t cell);

static bool IsForeignVanillaSlot(int32_t slot) {
    const int32_t bottle = slot - SLOT_BOTTLE_1;
    return bottle >= 0 && bottle < NEB_MM_VANILLA_COUNT && sForeignVanilla[bottle] != 0;
}

static void ResolveBottleName(PlayState* play, uint16_t item, const char** namePath) {
    if (item == NEB_FOREIGN_BASE && IsForeignVanillaSlot(play->pauseCtx.cursorSlot[PAUSE_ITEM])) {
        *namePath = sRutosLetterName;
        return;
    }
    const SOHCustomItemDefinition* selected = CustomItemRegistry_GetPauseItem();
    int8_t bottle = item == ITEM_CUSTOM && selected != NULL ? BottleForKey(selected->key) : NEB_NONE;

    if (bottle == NEB_NONE || (bottle == NEB_BOTTOMLESS && IsEmpty(bottle))) {
        return;
    }
    if (IsForeignContent(sSave.content[bottle])) {
        *namePath = sRutosLetterName;
        return;
    }
    *namePath = sContentNames[sSave.content[bottle] - ITEM_BOTTLE];
}

static void GiveIntoBottles(PlayState* play, uint8_t* item, bool* handled) {
    uint8_t given = *item;
    bool newBottle = given == ITEM_BOTTLE || given == ITEM_MILK_BOTTLE || given == ITEM_POE ||
                     given == ITEM_GOLD_DUST || given == ITEM_CHATEAU || given == ITEM_HYLIAN_LOACH ||
                     given == ITEM_LONGSHOT;
    int8_t bottle;

    if (*handled) {
        return;
    }
    switch (given) {
        case ITEM_LONGSHOT:
            given = ITEM_POTION_RED;
            break;
        case ITEM_MILK:
            given = ITEM_MILK_BOTTLE;
            break;
        case ITEM_CHATEAU_2:
            given = ITEM_CHATEAU;
            break;
        case ITEM_GOLD_DUST_2:
            given = ITEM_GOLD_DUST;
            break;
        case ITEM_HYLIAN_LOACH_2:
            given = ITEM_HYLIAN_LOACH;
            break;
        case ITEM_SEAHORSE_CAUGHT:
            given = ITEM_SEAHORSE;
            break;
    }
    if (newBottle) {
        bottle = FindVanillaSlot(ITEM_NONE) == NEB_NONE ? FindUnownedExtra() : NEB_NONE;
        if (bottle != NEB_NONE) {
            Acquire(bottle, given);
            *handled = true;
        }
        return;
    }
    if (given == ITEM_ZORA_EGG && HasRoomForZoraEgg()) {
        SetContent(NEB_BOTTOMLESS, given);
        *handled = true;
        return;
    }
    if (!IsBottleContent(given) || FindVanillaSlot(ITEM_BOTTLE) != NEB_NONE) {
        return;
    }
    bottle = FindOwnedHolding(ITEM_BOTTLE);
    if (bottle != NEB_NONE) {
        SetContent(bottle, given);
        *handled = true;
    }
}

static void ResyncSlotButtons(uint8_t slot) {
    for (uint8_t button = 1; button < NEB_BUTTON_COUNT; button++) {
        if (button == 4)
            continue;
        if ((*BottleButtonSlot(button - 1)) != slot || (*BottleButtonItem(button)) == ITEM_CUSTOM) {
            continue;
        }
        (*BottleButtonItem(button)) = gSaveContext.save.saveInfo.inventory.items[slot];
        if (gPlayState != NULL) {
            if (button >= S2H_ITEM_BUTTON_DPAD_FIRST) {
                Interface_Dpad_LoadItemIconImpl(gPlayState, HELD_ITEM_TO_DPAD(button));
            } else {
                Interface_LoadItemIconImpl(gPlayState, button);
            }
        }
    }
}

static void SettleLoan(void) {
    if (sLoan.slot == NEB_NONE) {
        return;
    }
    uint8_t now = gSaveContext.save.saveInfo.inventory.items[sLoan.slot];

    if (now != sLoan.lent) {
        SetContent(sLoan.bottle, now);
    }
    gSaveContext.save.saveInfo.inventory.items[sLoan.slot] = sLoan.original;
    ResyncSlotButtons((uint8_t)sLoan.slot);
    sLoan.slot = NEB_NONE;
}

static void LendContent(uint8_t content) {
    int8_t bottle;
    int8_t slot;

    SettleLoan();
    if (FindVanillaSlot(content) != NEB_NONE) {
        return;
    }
    bottle = FindOwnedHolding(content);
    if (bottle == NEB_NONE) {
        return;
    }
    slot = FindVanillaSlot(ITEM_NONE);
    sLoan.slot = slot != NEB_NONE ? slot : (int8_t)SLOT_BOTTLE_1;
    sLoan.bottle = bottle;
    sLoan.original = gSaveContext.save.saveInfo.inventory.items[sLoan.slot];
    sLoan.lent = content;
    gSaveContext.save.saveInfo.inventory.items[sLoan.slot] = content;
}

static void LendForEmptyBottleAsker(void* actor, bool* result) {
    if (*result) {
        LendContent(ITEM_BOTTLE);
    }
}

static bool HasRoomForZoraEgg(void) {
    return IsOwned(NEB_BOTTOMLESS) && sSave.content[NEB_BOTTOMLESS] == ITEM_ZORA_EGG &&
           sSave.bottomlessUses < NEB_ZORA_EGG_MAX;
}

static void LendRoomForZoraEgg(void* actor, bool* result) {
    if (!*result) {
        return;
    }
    if (!HasRoomForZoraEgg()) {
        LendContent(ITEM_BOTTLE);
        return;
    }
    SettleLoan();
    if (FindVanillaSlot(ITEM_BOTTLE) != NEB_NONE) {
        return;
    }
    const int8_t slot = FindVanillaSlot(ITEM_NONE);
    sLoan.slot = slot != NEB_NONE ? slot : (int8_t)SLOT_BOTTLE_1;
    sLoan.bottle = NEB_BOTTOMLESS;
    sLoan.original = gSaveContext.save.saveInfo.inventory.items[sLoan.slot];
    sLoan.lent = ITEM_BOTTLE;
    gSaveContext.save.saveInfo.inventory.items[sLoan.slot] = ITEM_BOTTLE;
}

// Link at zero hearts is about to ask Inventory_ConsumeFairy, which only looks in the vanilla slots.
static void LendFairyToFallingLink(void* actor, bool* result) {
    if (*result && gSaveContext.save.saveInfo.playerData.health <= 0) {
        LendContent(ITEM_FAIRY);
    }
}

static void CloseActorWindow(void* actor) {
    SettleLoan();
    RestoreButtons();
}

static bool NetHeld(void);
static void ResolveNetCatch(Player* player, PlayState* play);
static void GuardForeignVanilla(void) {
    for (int8_t bottle = 0; bottle < NEB_MM_VANILLA_COUNT; bottle++) {
        uint8_t* item = &gSaveContext.save.saveInfo.inventory.items[SLOT_BOTTLE_1 + bottle];
        if (sForeignVanilla[bottle] == 0 || *item == NEB_FOREIGN_BASE) {
            continue;
        }
        if (*item == ITEM_NONE) {
            sForeignVanilla[bottle] = 0;
            StoreForeignVanilla();
            continue;
        }
        *item = NEB_FOREIGN_BASE;
        ResyncSlotButtons(SLOT_BOTTLE_1 + bottle);
    }
}

static const char* NativeToken(uint8_t content) {
    for (uint8_t i = 0; i < ARRAY_COUNT(sNatives); i++) {
        if (sNatives[i].content == content) {
            return sNatives[i].token;
        }
    }
    return "empty";
}

static const char* ExtraToken(int8_t bottle) {
    return IsForeignContent(sSave.content[bottle]) ? NEB_RUTOS_LETTER_TOKEN : NativeToken(sSave.content[bottle]);
}

static const char* VanillaToken(int8_t bottle) {
    return sForeignVanilla[bottle] != 0
               ? NEB_RUTOS_LETTER_TOKEN
               : NativeToken(gSaveContext.save.saveInfo.inventory.items[SLOT_BOTTLE_1 + bottle]);
}

static int CompareTokens(const void* left, const void* right) {
    return strcmp(*(const char* const*)left, *(const char* const*)right);
}

static const char* ReadBottles(void) {
    static char text[512];
    const char* tokens[NEB_MM_VANILLA_COUNT + NEB_EXTRA_COUNT];
    size_t count = 0;
    for (int8_t bottle = 0; bottle < NEB_MM_VANILLA_COUNT; bottle++) {
        if (gSaveContext.save.saveInfo.inventory.items[SLOT_BOTTLE_1 + bottle] != ITEM_NONE) {
            tokens[count++] = VanillaToken(bottle);
        }
    }
    for (int8_t bottle = 0; bottle < NEB_EXTRA_COUNT; bottle++) {
        if (IsOwned(bottle)) {
            tokens[count++] = ExtraToken(bottle);
        }
    }
    qsort((void*)tokens, count, sizeof(tokens[0]), CompareTokens);
    size_t length = 0;
    text[0] = '\0';
    for (size_t i = 0; i < count; i++) {
        length += snprintf(text + length, sizeof(text) - length, "%s%s", i == 0 ? "" : ",", tokens[i]);
    }
    if (IsOwned(NEB_BOTTOMLESS)) {
        snprintf(text + length, sizeof(text) - length, "|%s*%u", ExtraToken(NEB_BOTTOMLESS), sSave.bottomlessUses);
    }
    return text;
}

static bool IsTokenNamed(const char* token, size_t length, const char* name) {
    return strlen(name) == length && strncmp(token, name, length) == 0;
}

static uint8_t ContentOfToken(const char* token, size_t length) {
    if (IsTokenNamed(token, length, NEB_RUTOS_LETTER_TOKEN)) {
        return NEB_FOREIGN_RUTOS_LETTER;
    }
    for (uint8_t i = 0; i < ARRAY_COUNT(sNatives); i++) {
        if (IsTokenNamed(token, length, sNatives[i].token)) {
            return sNatives[i].content;
        }
    }
    return ITEM_BOTTLE;
}

static void SetVanillaToken(int8_t bottle, const char* token, size_t length) {
    const uint8_t content = ContentOfToken(token, length);
    const bool isForeign = IsForeignContent(content);
    sForeignVanilla[bottle] = isForeign ? 1 : 0;
    gSaveContext.save.saveInfo.inventory.items[SLOT_BOTTLE_1 + bottle] = isForeign ? NEB_FOREIGN_BASE : content;
    ResyncSlotButtons(SLOT_BOTTLE_1 + bottle);
}

static void WriteBottles(const char* text) {
    char wanted[NEB_MM_VANILLA_COUNT + NEB_EXTRA_COUNT][32];
    size_t wantedCount = 0;
    const char* cursor = text;
    while (*cursor != '\0' && *cursor != '|' && wantedCount < ARRAY_COUNT(wanted)) {
        const size_t length = strcspn(cursor, ",|");
        snprintf(wanted[wantedCount++], sizeof(wanted[0]), "%.*s", (int)length, cursor);
        cursor += length + (cursor[length] == ',' ? 1 : 0);
    }
    bool isTaken[ARRAY_COUNT(wanted)] = { false };
    int8_t unmatchedVanilla[NEB_MM_VANILLA_COUNT];
    int8_t unmatchedExtra[NEB_EXTRA_COUNT];
    size_t vanillaLeft = 0;
    size_t extraLeft = 0;
    for (int8_t bottle = 0; bottle < NEB_MM_VANILLA_COUNT + NEB_EXTRA_COUNT; bottle++) {
        const bool isVanilla = bottle < NEB_MM_VANILLA_COUNT;
        const int8_t index = isVanilla ? bottle : (int8_t)(bottle - NEB_MM_VANILLA_COUNT);
        if (isVanilla ? gSaveContext.save.saveInfo.inventory.items[SLOT_BOTTLE_1 + index] == ITEM_NONE
                      : !IsOwned(index)) {
            continue;
        }
        const char* token = isVanilla ? VanillaToken(index) : ExtraToken(index);
        bool isMatched = false;
        for (size_t i = 0; i < wantedCount && !isMatched; i++) {
            isMatched = !isTaken[i] && strcmp(wanted[i], token) == 0;
            isTaken[i] = isTaken[i] || isMatched;
        }
        if (!isMatched && isVanilla) {
            unmatchedVanilla[vanillaLeft++] = index;
        } else if (!isMatched) {
            unmatchedExtra[extraLeft++] = index;
        }
    }
    size_t vanillaUsed = 0;
    size_t extraUsed = 0;
    for (size_t i = 0; i < wantedCount; i++) {
        if (isTaken[i]) {
            continue;
        }
        const size_t length = strlen(wanted[i]);
        const uint8_t content = ContentOfToken(wanted[i], length);
        if (vanillaUsed < vanillaLeft) {
            SetVanillaToken(unmatchedVanilla[vanillaUsed++], wanted[i], length);
        } else if (extraUsed < extraLeft) {
            SetContent(unmatchedExtra[extraUsed++], content);
        } else if (IsForeignContent(content)) {
            AddForeignBottle(content);
        } else {
            AddBottle(content);
        }
    }
    StoreForeignVanilla();
    const char* bottomless = strchr(text, '|');
    if (bottomless != NULL && IsOwned(NEB_BOTTOMLESS)) {
        const char* uses = strchr(bottomless, '*');
        const size_t length = uses != NULL ? (size_t)(uses - bottomless - 1) : strlen(bottomless + 1);
        sSave.content[NEB_BOTTOMLESS] = ContentOfToken(bottomless + 1, length);
        sSave.bottomlessUses = uses != NULL ? (uint8_t)atoi(uses + 1) : 0;
        StoreBottles();
        ShowContent(NEB_BOTTOMLESS);
    }
}

static void ForeignButtonIcon(PlayState* play, u8 button, u16 item, const char** iconPath) {
    const int8_t bottle = VanillaBottleOnButton(button);
    if (bottle != NEB_NONE && sForeignVanilla[bottle] != 0) {
        *iconPath = sRutosLetterIcon;
    }
}

void KaleidoScope_DrawTexQuadRGBA32(GraphicsContext* gfxCtx, TexturePtr texture, u16 width, u16 height, u16 point);
static void ForeignPauseIcon(PlayState* play, s32 slot, s32 item, Vtx* vertices) {
    if (!IsForeignVanillaSlot(slot)) {
        return;
    }
    OPEN_DISPS(play->state.gfxCtx);
    gSPVertex(POLY_OPA_DISP++, (uintptr_t)vertices, 4, 0);
    KaleidoScope_DrawTexQuadRGBA32(play->state.gfxCtx, (TexturePtr)sRutosLetterIcon, 32, 32, 0);
    CLOSE_DISPS(play->state.gfxCtx);
}

static void SilenceNetSwing(Player* player) {
    for (int i = 0; i < ARRAY_COUNT(player->meleeWeaponQuads); ++i) {
        player->meleeWeaponQuads[i].base.atFlags &= ~AT_ON;
    }
}

static void CloseFrame(void) {
    sAcquiredBottle = NEB_NONE;
    GuardForeignVanilla();
    if (gPlayState && NetHeld()) {
        Player* player = GET_PLAYER(gPlayState);
        // The swing skips the upper action, and the host puts away an item whose upper action stops running.
        Z64Items_KeepHeld(sApi);
        SilenceNetSwing(player);
        if (player->meleeWeaponState != 0 || sNetCaptureFrames > 0)
            ResolveNetCatch(player, gPlayState);
        if (sNetCaptureFrames > 0)
            --sNetCaptureFrames;
    }
    SettleLoan();
    RestoreButtons();
}

static int32_t GetBottomlessUses(const char* key) {
    return IsEmpty(NEB_BOTTOMLESS) ? 0 : sSave.bottomlessUses;
}

static void ForgetBottles(void) {
    memset(&sSave, 0, sizeof(sSave));
    for (int8_t bottle = 0; bottle < NEB_BOTTLE_COUNT; bottle++) {
        sSave.content[bottle] = ITEM_BOTTLE;
    }
    sSave.bottomlessUses = 0;
}

static void AdoptLegacyBottles(void) {
    NebLegacySave legacy;

    if (!sApi->StorageHas(NEB_MOD_NAME, NEB_LEGACY_SAVE_FIELD) ||
        sApi->StorageGet(NEB_MOD_NAME, NEB_LEGACY_SAVE_FIELD, &legacy, sizeof(legacy)) != sizeof(legacy)) {
        return;
    }
    if (IsOwned(NEB_BOTTOMLESS)) {
        gSaveContext.save.saveInfo.inventory.items[SLOT_BOTTLE_4] = ITEM_NONE;
        sSave.content[NEB_BOTTOMLESS] =
            IsBottleContent(legacy.bottomlessContent) ? legacy.bottomlessContent : ITEM_BOTTLE;
        sSave.bottomlessUses = legacy.bottomlessUses;
    }
    for (uint8_t index = 0; index < NEB_LEGACY_BOTTLE_COUNT; index++) {
        uint8_t content = legacy.bottles[index];
        bool isShown = index % NEB_LEGACY_WHEEL_SIZE == legacy.active[index / NEB_LEGACY_WHEEL_SIZE];

        if (content == NEB_LEGACY_EMPTY || isShown) {
            continue;
        }
        AddBottle(content);
    }
    sApi->StorageRemove(NEB_MOD_NAME, NEB_LEGACY_SAVE_FIELD);
    StoreBottles();
}

static void LoadBottles(int32_t fileNum) {
    ForgetBottles();
    sLoan.slot = NEB_NONE;
    sButtonsToRestore = 0;
    memset(sForeignVanilla, 0, sizeof(sForeignVanilla));
    sApi->StorageGet(NEB_MOD_NAME, "foreign_vanilla", sForeignVanilla, sizeof(sForeignVanilla));
    sApi->StorageGet(NEB_MOD_NAME, NEB_SAVE_FIELD, &sSave, sizeof(sSave));
    for (int8_t bottle = 0; bottle < NEB_BOTTLE_COUNT; bottle++) {
        if (!IsBottleContent(sSave.content[bottle]) && !IsForeignContent(sSave.content[bottle])) {
            sSave.content[bottle] = ITEM_BOTTLE;
        }
    }
    AdoptLegacyBottles();
    for (uint8_t slot = SLOT_BOTTLE_5; slot <= SLOT_BOTTLE_6; ++slot) {
        uint8_t content = gSaveContext.save.saveInfo.inventory.items[slot];
        int8_t bottle = FindUnownedExtra();
        if (IsBottleContent(content) && bottle != NEB_NONE) {
            Acquire(bottle, content);
            gSaveContext.save.saveInfo.inventory.items[slot] = ITEM_NONE;
            for (uint8_t button = 1; button < NEB_BUTTON_COUNT; ++button) {
                if (button == 4 || *BottleButtonSlot(button - 1) != slot)
                    continue;
                sApi->EquipCustomItem(button, sBottleKeys[bottle]);
            }
        }
    }
    for (int8_t bottle = 0; bottle < NEB_BOTTLE_COUNT; bottle++) {
        ShowContent(bottle);
    }
}

static uint8_t NetContentOf(Actor* actor) {
    if (actor->id == ACTOR_EN_ELF) {
        int type = FAIRY_GET_TYPE(actor);
        return type == FAIRY_TYPE_2 || type == FAIRY_TYPE_6 ? ITEM_FAIRY : ITEM_NONE;
    }
    if (actor->id == ACTOR_EN_BUTTE)
        return ITEM_FAIRY;
    for (uint8_t index = 0; index < ARRAY_COUNT(sNetCatch); index++) {
        if (sNetCatch[index].actorId == actor->id) {
            return sNetCatch[index].item;
        }
    }
    return ITEM_NONE;
}

static Vec3f sNetCatchPoints[9];
static bool sNetCatchPointsValid;
static bool IsInFrontOfPlayer(Player* player, Actor* actor) {
    if (Math_Vec3f_DistXZ(&player->actor.world.pos, &actor->world.pos) < 160.0f &&
        fabsf(player->actor.world.pos.y - actor->world.pos.y) < 120.0f)
        return true;
    if (sNetCatchPointsValid) {
        for (int i = 0; i < ARRAY_COUNT(sNetCatchPoints); ++i)
            if (Math_Vec3f_DistXYZ(&actor->world.pos, &sNetCatchPoints[i]) < 100.0f)
                return true;
        return false;
    }
    f32 deltaX = actor->world.pos.x - player->actor.world.pos.x;
    f32 deltaZ = actor->world.pos.z - player->actor.world.pos.z;
    s32 angleDiff = ABS((s16)(Math_Atan2S(deltaX, deltaZ) - player->actor.shape.rot.y));

    if (SQ(deltaX) + SQ(deltaZ) >= SQ(NEB_CATCH_RANGE)) {
        return false;
    }
    return angleDiff < 0x4000;
}

static Actor* FindCatchableActor(Player* player, PlayState* play, uint8_t* content) {
    static const uint8_t categories[] = { ACTORCAT_SWITCH, ACTORCAT_BG,    ACTORCAT_PLAYER, ACTORCAT_EXPLOSIVE,
                                          ACTORCAT_NPC,    ACTORCAT_ENEMY, ACTORCAT_PROP,   ACTORCAT_ITEMACTION,
                                          ACTORCAT_MISC,   ACTORCAT_BOSS,  ACTORCAT_DOOR,   ACTORCAT_CHEST };

    for (uint8_t index = 0; index < ARRAY_COUNT(categories); index++) {
        for (Actor* actor = play->actorCtx.actorLists[categories[index]].first; actor != NULL; actor = actor->next) {
            uint8_t caught = actor->update == NULL ? ITEM_NONE : NetContentOf(actor);

            if (caught != ITEM_NONE && IsInFrontOfPlayer(player, actor)) {
                *content = caught;
                return actor;
            }
        }
    }
    return NULL;
}

void EnButte_Update(Actor* butterfly, PlayState* play);
void EnButte_Draw(Actor* butterfly, PlayState* play);

static bool CatchShuffledButterfly(Player* player, PlayState* play, Actor* butterfly) {
    if (gSaveContext.save.shipSaveInfo.saveType != SAVETYPE_RANDO ||
        gSaveContext.save.shipSaveInfo.rando.randoSaveOptions[RO_SHUFFLE_BUTTERFLIES] == RO_GENERIC_OFF ||
        butterfly->update == EnButte_Update || butterfly->draw == EnButte_Draw) {
        return false;
    }

    // Let the shuffled actor queue its own check with the net's catch point as the lure for this update.
    PlayerItemAction heldAction = player->heldItemAction;
    Vec3f tip = player->meleeWeaponInfo[0].tip;
    player->heldItemAction = PLAYER_IA_DEKU_STICK;
    player->meleeWeaponInfo[0].tip = butterfly->world.pos;
    butterfly->update(butterfly, play);
    player->meleeWeaponInfo[0].tip = tip;
    player->heldItemAction = heldAction;
    return true;
}

static void ResolveNetCatch(Player* player, PlayState* play) {
    uint8_t content = ITEM_NONE;
    Actor* caught = FindCatchableActor(player, play, &content);

    if (caught == NULL) {
        return;
    }
    if (caught->id == ACTOR_EN_BUTTE) {
        if (CatchShuffledButterfly(player, play, caught)) {
            return;
        }
        Vec3f at = caught->world.pos;
        Actor_Spawn(&play->actorCtx, play, ACTOR_EN_ELF, at.x, at.y, at.z, 0, 0, 0,
                    FAIRY_PARAMS(FAIRY_TYPE_2, false, 0));
        Actor_Kill(caught);
        sCatchMessage = "The butterfly becomes a fairy!";
        return;
    }
    if (!HasEmptyBottle()) {
        sCatchMessage = "The net comes up full, and there&is no empty bottle to hold what&it caught.";
        return;
    }
    Item_Give(play, content);
    Actor_Kill(caught);
    Audio_PlayFanfare(NA_BGM_GET_ITEM);
    sCatchMessage = "The net scoops it up, and it lands&in an empty bottle.";
}

s32 Player_UpperAction_1(Player* player, PlayState* play);
static int32_t HoldNet(Player* player, PlayState* play) {
    int result = Player_UpperAction_1(player, play);
    SilenceNetSwing(player);
    if (player->meleeWeaponState) {
        if (!sIsCatchResolved) {
            sIsCatchResolved = true;
            ResolveNetCatch(player, play);
        }
    } else
        sIsCatchResolved = false;
    return result;
}
static bool NetHeld(void) {
    const char* key = CustomItemRegistry_GetHeldKey();
    return key && !strcmp(key, NEB_NET_KEY);
}
static void NetSwordHand(Player* player, int32_t limb, Gfx** dl, Gfx* original, Vec3f* pos) {
    if (player != GET_PLAYER(gPlayState)) {
        RemoteVisualState visual;
        if (limb == PLAYER_LIMB_L_HAND && ReadRemoteVisual(player, &visual)) {
            *dl = (Gfx*)(visual.adult ? gLinkAdultLeftHandClosedNearDL : gLinkChildLeftFistNearDL);
        }
        return;
    }

    if (gPlayState == NULL || player != GET_PLAYER(gPlayState)) {
        return;
    }

    if (NetHeld() && limb == PLAYER_LIMB_L_HAND)
        *dl = (Gfx*)(LINK_IS_ADULT ? gLinkAdultLeftHandClosedNearDL : gLinkChildLeftFistNearDL);
}
static void DrawNetInHand(PlayState* play, Player* player, int32_t limb) {
    RemoteVisualState visual;
    bool local = player == GET_PLAYER(play);
    bool held = local ? NetHeld() : ReadRemoteVisual(player, &visual);
    if (!held || limb != PLAYER_LIMB_L_HAND) {
        return;
    }
    Matrix_Push();
    float scale = player->actor.scale.x != 0 ? 1 / player->actor.scale.x : 1;
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    Matrix_RotateX(DEG_TO_RAD(NEB_NET_HELD_ROT_X), MTXMODE_APPLY);
    Matrix_RotateY(DEG_TO_RAD(NEB_NET_HELD_ROT_Y), MTXMODE_APPLY);
    Matrix_RotateZ(DEG_TO_RAD(NEB_NET_HELD_ROT_Z), MTXMODE_APPLY);
    Matrix_Translate(NEB_NET_HELD_OFFSET_X, NEB_NET_HELD_OFFSET_Y, NEB_NET_HELD_OFFSET_Z, MTXMODE_APPLY);
    Matrix_Scale(NEB_NET_HELD_SCALE, NEB_NET_HELD_SCALE, NEB_NET_HELD_SCALE, MTXMODE_APPLY);
    if (local) {
        for (int i = 0; i < ARRAY_COUNT(sNetCatchPoints); i++) {
            float t = (float)i / (ARRAY_COUNT(sNetCatchPoints) - 1);
            Vec3f sample = { -57 * t, 55 * t, 0 };
            Matrix_MultVec3f(&sample, &sNetCatchPoints[i]);
        }
        sNetCatchPointsValid = true;
    }
    uint32_t savedRemoteEnv = CaptureRemoteLimbEnv(play);
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_MODELVIEW | G_MTX_LOAD);
    gSPDisplayList(POLY_OPA_DISP++, (Gfx*)sNetDL);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_MODELVIEW | G_MTX_LOAD);
    gSPDisplayList(POLY_XLU_DISP++, (Gfx*)sNetXluDL);
    CLOSE_DISPS(play->state.gfxCtx);
    Matrix_Pop();

    if (player != GET_PLAYER(play)) {
        RestoreRemoteLimbEnv(play, savedRemoteEnv);
    }
}

static void DrawNetInHand_Mm(Player* player, s32 limbIndex) {
    DrawNetInHand(gPlayState, player, limbIndex);
}

void func_80833864(PlayState* play, Player* player, s32 meleeWeaponAnim);
void Player_UseItem(PlayState* play, Player* player, ItemId item);

static bool CanScoopUnderwater(Player* player) {
    return player->transformation == PLAYER_FORM_ZORA && (player->stateFlags1 & PLAYER_STATE1_8000000);
}

static void SwingNetRequest(Player* player, PlayState* play) {
    sNetCaptureFrames = 12;
    if (CanScoopUnderwater(player)) {
        Actor_PlaySfx(&player->actor, NA_SE_IT_SWORD_SWING);
        return;
    }
    func_80833864(play, player, PLAYER_MWA_FORWARD_SLASH_1H);
}

static void UseUnderwaterNet(Player* player, Input* input) {
    PlayState* play = gPlayState;
    if (play == NULL || player != GET_PLAYER(play) || !CanScoopUnderwater(player) ||
        IS_PAUSED(&play->pauseCtx) || play->msgCtx.msgMode != MSGMODE_NONE || Player_InCsMode(play) ||
        (player->stateFlags1 & (PLAYER_STATE1_DEAD | PLAYER_STATE1_TALKING | PLAYER_STATE1_CARRYING_ACTOR)) ||
        play->bButtonAmmoPlusOne != 0 || (player->stateFlags3 & PLAYER_STATE3_START_CHANGING_HELD_ITEM)) {
        return;
    }

    int pressedButton = -1;
    const uint8_t buttonCount = GetItemButtonCount();
    for (uint8_t button = EQUIP_SLOT_C_LEFT; button < buttonCount; ++button) {
        const char* key = sApi->GetEquippedCustomItem(button);
        if (sHeldButtonMasks[button] == 0 || key == NULL || strcmp(key, NEB_NET_KEY) != 0) {
            continue;
        }
        if (IS_HELD_DPAD(button)) {
            gSaveContext.shipSaveContext.dpad.status[HELD_ITEM_TO_DPAD(button)] = BTN_ENABLED;
        } else {
            gSaveContext.buttonStatus[button] = BTN_ENABLED;
        }
        if (pressedButton < 0 && (input->press.button & sHeldButtonMasks[button])) {
            pressedButton = button;
        }
    }
    if (pressedButton < 0) {
        return;
    }

    input->press.button &= ~sHeldButtonMasks[pressedButton];
    if (NetHeld() && player->heldItemAction == PLAYER_IA_CUSTOM) {
        SwingNetRequest(player, play);
        return;
    }

    // Only the take-out call needs the water restriction bypassed. Movement keeps its normal water state.
    player->heldItemButton = pressedButton;
    player->stateFlags1 &= ~PLAYER_STATE1_8000000;
    Player_UseItem(play, player, ITEM_CUSTOM);
    player->stateFlags1 |= PLAYER_STATE1_8000000;
}

static void TakeOutNet(PlayState* play, Player* player) {
    sNetCatchPointsValid = false;
    sIsCatchResolved = false;
    sCatchMessage = NULL;
}

static void PutNetAway(Player* player, PlayState* play) {
    sNetCaptureFrames = 0;
    for (int i = 0; i < ARRAY_COUNT(player->meleeWeaponQuads); ++i) {
        player->meleeWeaponQuads[i].base.atFlags |= AT_ON;
    }
}

static void DrawNetGetItem(PlayState* play, GetItemEntry* getItemEntry) {
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    Matrix_RotateY((s16)(play->gameplayFrames * 2) * 0.01f, MTXMODE_APPLY);
    Matrix_Scale(NEB_NET_GIVE_SCALE, NEB_NET_GIVE_SCALE, NEB_NET_GIVE_SCALE, MTXMODE_APPLY);
    gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gSPDisplayList(POLY_OPA_DISP++, (Gfx*)sNetDL);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_MODELVIEW | G_MTX_LOAD);
    gSPDisplayList(POLY_XLU_DISP++, (Gfx*)sNetXluDL);
    CLOSE_DISPS(play->state.gfxCtx);
}

static const SOHCustomItemRandomizer sNetRandomizer = {
    sizeof(SOHCustomItemRandomizer), 0, SOH_CUSTOM_ITEM_TYPE_ITEM, 0, 1, NEB_NET_KEY, NEB_NET_KEY, "",
};
static const SOHCustomItemRandomizer sBottomlessRandomizer = {
    sizeof(SOHCustomItemRandomizer), SOH_CUSTOM_ITEM_RANDO_NO_EXTRA_COPY, SOH_CUSTOM_ITEM_TYPE_ITEM, 0, 1, NEB_BOTTOMLESS_KEY, NEB_BOTTOMLESS_KEY, "",
};

static bool sRemoteVisualReady;
static bool sRemoteVisualSent;
static uint32_t sRemoteVisualFrame;
static RemoteVisualState sLastRemoteVisual;

static void ReceiveRemoteVisual(const SOHNetMessage* message) {
    (void)message;
}

static bool ReadRemoteVisual(Player* player, RemoteVisualState* visual) {
    if (!sRemoteVisualReady || gPlayState == NULL || player == GET_PLAYER(gPlayState)) {
        return false;
    }
    uint32_t peerId = sApi->GetNetPeerIdForActor(&player->actor);
    if (peerId == 0 ||
        sApi->GetNetPeerState(peerId, "nei.not_enough_bottles.visual", visual, sizeof(*visual)) != sizeof(*visual)) {
        return false;
    }
    if (visual->active != 1 || visual->adult > 1 || visual->scene != gPlayState->sceneId || visual->flags[0] > 255 ||
        (player->stateFlags2 & PLAYER_STATE2_DISABLE_DRAW)) {
        return false;
    }
    for (uint32_t i = 0; i < ARRAY_COUNT(visual->values); i++) {
        if (!isfinite(visual->values[i]) || fabsf(visual->values[i]) > 10000000.0f) {
            return false;
        }
    }
    return true;
}

static void PublishRemoteVisual(void) {
    if (!sRemoteVisualReady) {
        return;
    }
    RemoteVisualState visual = { 0 };
    PlayState* play = gPlayState;
    visual.scene = -1;
    if (play != NULL) {
        Player* player = GET_PLAYER(play);
        visual.scene = play->sceneId;
        visual.adult = LINK_IS_ADULT;
        visual.active = (NetHeld());
        if (visual.active) {}
        if (sRemoteVisualSent && (uint32_t)(play->gameplayFrames - sRemoteVisualFrame) < REMOTE_VISUAL_INTERVAL) {
            return;
        }
    }
    if (!sRemoteVisualSent || memcmp(&visual, &sLastRemoteVisual, sizeof(visual)) != 0) {
        if (sApi->SetNetPeerState("nei.not_enough_bottles.visual", &visual, sizeof(visual))) {
            sLastRemoteVisual = visual;
            sRemoteVisualSent = true;
            sRemoteVisualFrame = play != NULL ? play->gameplayFrames : 0;
        }
    }
}

static void InitRemoteVisuals(void) {
    if (!SOH_MOD_API_HAS(sApi, RegisterNetChannel) || !SOH_MOD_API_HAS(sApi, SetNetPeerState) ||
        !SOH_MOD_API_HAS(sApi, GetNetPeerState) || !SOH_MOD_API_HAS(sApi, GetNetPeerIdForActor)) {
        return;
    }
    sRemoteVisualReady = sApi->RegisterNetChannel("nei.not_enough_bottles.visual", 1, ReceiveRemoteVisual);
    if (sRemoteVisualReady) {
        SOH_REGISTER_HOOK(sApi, OnGameFrameUpdate, PublishRemoteVisual);
    }
}

static uint32_t CaptureRemoteLimbEnv(PlayState* play) {
    Gfx* begin = play->state.gfxCtx->polyOpa.start;
    Gfx* cursor = play->state.gfxCtx->polyOpa.p;
    while (cursor > begin) {
        cursor--;
        if (((cursor->words.w0 >> 24) & 255) == G_SETENVCOLOR) {
            return (uint32_t)cursor->words.w1;
        }
    }
    return UINT32_MAX;
}

static void RestoreRemoteLimbEnv(PlayState* play, uint32_t color) {
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    gDPPipeSync(POLY_OPA_DISP++);
    gDPSetPrimColor(POLY_OPA_DISP++, 0, 0, 255, 255, 255, 255);
    gDPSetEnvColor(POLY_OPA_DISP++, color >> 24, (color >> 16) & 255, (color >> 8) & 255, color & 255);
    gSPLoadGeometryMode(POLY_OPA_DISP++, G_ZBUFFER | G_SHADE | G_CULL_BACK | G_LIGHTING | G_SHADING_SMOOTH);
    CLOSE_DISPS(play->state.gfxCtx);
}

SOH_MOD_EXPORT void ModSetApi(const SOHModApi* api) {
    sApi = api;
}

SOH_MOD_EXPORT const SOHModRequirements* ModGetRequirements(void) {
    return &sRequirements;
}

static void DrawBottleModel(PlayState* play, bool black) {
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Opa(play->state.gfxCtx);
    gSPMatrix(POLY_OPA_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_MODELVIEW | G_MTX_LOAD);
    gSPDisplayList(POLY_OPA_DISP++, (Gfx*)gGiEmptyBottleCorkDL);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    if (black) {
        gDPSetGrayscaleColor(POLY_XLU_DISP++, 28, 28, 36, 255);
        gSPGrayscale(POLY_XLU_DISP++, true);
    }
    gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_MODELVIEW | G_MTX_LOAD);
    gSPDisplayList(POLY_XLU_DISP++, (Gfx*)gGiEmptyBottleGlassDL);
    if (black) {
        gSPGrayscale(POLY_XLU_DISP++, false);
    }
    CLOSE_DISPS(play->state.gfxCtx);
}
static void DrawExtraBottle(PlayState* play, GetItemEntry* entry) {
    DrawBottleModel(play, false);
}
static void DrawBottomlessBottle(PlayState* play, GetItemEntry* entry) {
    DrawBottleModel(play, true);
}

static bool RegisterNet(void) {
    SOHCustomItemDefinition net = Z64Items_Define(NEB_NET_KEY, sNetIconTex, sNetNameTex);

    Z64Items_SetButtons(&net, SOH_CUSTOM_ITEM_C_BUTTON | SOH_CUSTOM_ITEM_DPAD);
    Z64Items_SetPlacement(&net, SOH_ITEM_PAGE_VANILLA, SLOT_BOTTLE_5, 0);
    Z64Items_SetTextbox(&net, "You got the %rNet%w! A&long-handled net that scoops&up what a bottle would.^"
                              "Swing it with %y\xB2%w at a fairy, a&fish, a bug or a flame and it&"
                              "lands in an empty bottle.");
    Z64Items_SetPauseText(&net, "%rNet&%wSwing it with %y\xB2%w to catch something&into an empty bottle.");
    Z64Items_SetAction(&net, TakeOutNet, HoldNet);
    Z64Items_SetMeleeWeapon(&net, 2);
    Z64Items_SetHeldCallbacks(&net, SwingNetRequest, PutNetAway, NULL);
    net.modelGroup = PLAYER_MODELGROUP_SWORD_AND_SHIELD;
    net.getItemEntry.drawFunc = DrawNetGetItem;
    Z64Items_SetLogic(&net, &sNetRandomizer);
    return Z64Items_Register(sApi, &net);
}

static bool RegisterBottomless(void) {
    SOHCustomItemDefinition bottomless = Z64Items_Define(NEB_BOTTOMLESS_KEY, sBottomlessIconTex, sBottomlessNameTex);

    Z64Items_SetButtons(&bottomless, SOH_CUSTOM_ITEM_C_BUTTON | SOH_CUSTOM_ITEM_DPAD);
    bottomless.flags |= SOH_CUSTOM_ITEM_WEARABLE;
    Z64Items_SetPlacement(&bottomless, SOH_ITEM_PAGE_VANILLA, SLOT_BOTTLE_6, 0);
    Z64Items_SetAmmo(&bottomless, GetBottomlessUses);
    Z64Items_SetTextbox(&bottomless,
                        "You got the %rBottomless Bottle%w!&A bottle that never empties at&once.^"
                        "Whatever you put in it lasts&for several uses: the number&on its button counts them&"
                        "down.");
    Z64Items_SetPauseText(&bottomless, "%rBottomless Bottle&%wIt holds one content for several&"
                                       "uses. The number counts them&down.");
    bottomless.getItemEntry.drawFunc = DrawBottomlessBottle;
    Z64Items_SetLogic(&bottomless, &sBottomlessRandomizer);
    return Z64Items_Register(sApi, &bottomless);
}

// Each seeded extra bottle is one of MM's own bottle items; GiveIntoBottles routes it past the vanilla slots.
static const int32_t sBottlePoolSources[] = {
    RI_BOTTLE_EMPTY, RI_BOTTLE_MILK, RI_BOTTLE_RED_POTION, RI_BOTTLE_GOLD_DUST, RI_BOTTLE_CHATEAU_ROMANI,
};

// MM's fifth and sixth native bottles already fill the first two extras, so only the rest add to the pool.
static uint16_t GetExtraBottlePoolCount(int8_t bottle) {
    return bottle >= NEB_NATIVE_OVERFLOW_EXTRAS ? 1 : 0;
}

static bool RegisterExtraBottle(int8_t bottle) {
    SOHCustomItemDefinition extra =
        Z64Items_Define(sBottleKeys[bottle], (const char*)gItemIcons[ITEM_BOTTLE], gEmptyBottleItemNameENGTex);

    Z64Items_SetButtons(&extra, SOH_CUSTOM_ITEM_C_BUTTON | SOH_CUSTOM_ITEM_DPAD);
    extra.flags |= SOH_CUSTOM_ITEM_WEARABLE;
    Z64Items_SetPlacement(&extra, SOH_ITEM_PAGE_VANILLA, sExtraCells[bottle], sExtraPriorities[bottle]);
    extra.getItemEntry = ItemTable_RetrieveEntry(MOD_NONE, GI_BOTTLE);
    extra.getItemEntry.textId = 0;
    extra.getItemEntry.drawFunc = DrawExtraBottle;
    extra.onAcquire = NoteAcquiredBottle;
    extra.onReceive = ReceiveExtraBottle;
    Z64Items_SetTextbox(&extra, "You got an %rEmpty Bottle%w! You&can put something in this&bottle.");
    Z64Items_SetPauseText(&extra, "%rBottle&%wWhatever it holds, %y\xB2%w uses it like&any other bottle.");
    const SOHCustomItemRandomizer randomizer = {
        sizeof(SOHCustomItemRandomizer),
        0,
        SOH_CUSTOM_ITEM_TYPE_ITEM,
        0,
        GetExtraBottlePoolCount(bottle),
        sBottleKeys[bottle],
        sBottleKeys[bottle],
        "",
        NULL,
        NULL,
        0,
        false,
        sBottlePoolSources,
        ARRAY_COUNT(sBottlePoolSources),
    };
    Z64Items_SetLogic(&extra, &randomizer);
    return Z64Items_Register(sApi, &extra);
}

static bool RegisterSharedBottle(const char* key, const char* icon, const char* name, const char* text) {
    SOHCustomItemDefinition shared = Z64Items_Define(key, icon, name);

    shared.presentationFlags = SOH_ITEM_HIDE_FROM_KALEIDO | SOH_ITEM_HIDE_FROM_SAVE_EDITOR;
    shared.getItemEntry = ItemTable_RetrieveEntry(MOD_NONE, GI_BOTTLE);
    shared.getItemEntry.textId = 0;
    shared.getItemEntry.drawFunc = DrawExtraBottle;
    shared.onReceive = ReceiveSharedBottle;
    Z64Items_SetTextbox(&shared, text);
    const SOHCustomItemRandomizer randomizer = {
        sizeof(SOHCustomItemRandomizer), 0, SOH_CUSTOM_ITEM_TYPE_ITEM, 0, 0, key, key, "",
    };
    Z64Items_SetLogic(&shared, &randomizer);
    return Z64Items_Register(sApi, &shared);
}

static void RegisterSharedBottles(void) {
    for (uint8_t i = 0; i < ARRAY_COUNT(sSharedBottles); i++) {
        const NebSharedBottle* bottle = &sSharedBottles[i];
        RegisterSharedBottle(bottle->key, (const char*)gItemIcons[bottle->content],
                             sContentNames[bottle->content - ITEM_BOTTLE], bottle->text);
    }
    RegisterSharedBottle(NEB_RUTOS_LETTER_KEY, sRutosLetterIcon, sRutosLetterName,
                         "You got a %rBottle with Ruto's Letter%w!&It smells of Zora's Domain.");
}

static void TickBottles(void) {
    CloseFrame();
    if (!gPlayState || gPlayState->pauseCtx.state != 0)
        return;
    for (int8_t bottle = 0; bottle < NEB_BOTTLE_COUNT; ++bottle) {
        if (!IsOwned(bottle) || sSave.content[bottle] != ITEM_HOT_SPRING_WATER)
            continue;
        if (!sSave.hotWaterFrames[bottle])
            sSave.hotWaterFrames[bottle] = 60 * 20;
        if (--sSave.hotWaterFrames[bottle] == 0)
            SetContent(bottle, ITEM_SPRING_WATER);
        else if (sSave.hotWaterFrames[bottle] % 20 == 0)
            StoreBottles();
    }
}
static void ClosePlayerFrame(Player* player) {
    CloseFrame();
}

SOH_MOD_EXPORT void ModInit(void) {
    InitRemoteVisuals();
    if (!SOH_MOD_API_HAS(sApi, StorageRemove) || !SOH_MOD_API_HAS(sApi, KeepCustomItemHeld)) {
        return;
    }
    if (!RegisterNet() || !RegisterBottomless()) {
        return;
    }
    for (int8_t bottle = 0; bottle < NEB_EXTRA_COUNT; bottle++) {
        if (!RegisterExtraBottle(bottle)) {
            return;
        }
    }
    if (SOH_MOD_API_HAS(sApi, PublishService))
        sApi->PublishService("nei.bottles.fill_chateau", (void*)FillChateauBottle);
    if (SOH_MOD_API_HAS(sApi, PublishService)) {
        sApi->PublishService("nei.bottles.read", (void*)ReadBottles);
        sApi->PublishService("nei.bottles.write", (void*)WriteBottles);
    }
    RegisterSharedBottles();
    SOH_REGISTER_HOOK(sApi, OnPlayerUpdate, SayTimeAndPlace);
    SOH_REGISTER_HOOK(sApi, OnInterfaceResolveButtonIcon, ForeignButtonIcon);
    SOH_REGISTER_HOOK(sApi, OnKaleidoItemDraw, ForeignPauseIcon);
    SOH_REGISTER_HOOK_FOR_ID(sApi, ShouldActorUpdate, ACTOR_EN_ZORAEGG, LendRoomForZoraEgg);
    SOH_REGISTER_HOOK_FOR_ID(sApi, OnActorUpdate, ACTOR_EN_ZORAEGG, CloseActorWindow);
    SOH_REGISTER_HOOK(sApi, OnPlayerFilterInput, UseUnderwaterNet);
    SOH_REGISTER_HOOK(sApi, OnPlayerResolveLimbDraw, NetSwordHand);
    SOH_REGISTER_HOOK(sApi, OnPlayerPostLimbDraw, DrawNetInHand_Mm);
    sApi->RegisterVB(VB_UPDATE_BOTTLE_ITEM, CatchBottleWrite);
    sApi->RegisterVB(VB_GET_ITEM_ON_BUTTON, ShowEmptyBottleToSwing);
    SOH_REGISTER_HOOK(sApi, OnPlayerResolveItemAction, ResolveBottleAction);
    SOH_REGISTER_HOOK(sApi, OnResolveItemGive, GiveIntoBottles);
    SOH_REGISTER_HOOK(sApi, OnKaleidoResolveName, ResolveBottleName);
    SOH_REGISTER_HOOK(sApi, OnPlayerUpdate, ClosePlayerFrame);
    SOH_REGISTER_HOOK(sApi, OnGameFrameUpdate, TickBottles);
    SOH_REGISTER_HOOK(sApi, OnLoadFile, LoadBottles);
    SOH_REGISTER_HOOK_FOR_ID(sApi, ShouldActorUpdate, ACTOR_PLAYER, LendFairyToFallingLink);
    for (uint8_t i = 0; i < ARRAY_COUNT(sEmptyBottleAskers); i++) {
        SOH_REGISTER_HOOK_FOR_ID(sApi, ShouldActorUpdate, sEmptyBottleAskers[i], LendForEmptyBottleAsker);
        SOH_REGISTER_HOOK_FOR_ID(sApi, OnActorUpdate, sEmptyBottleAskers[i], CloseActorWindow);
    }
    LoadBottles(0);
}
