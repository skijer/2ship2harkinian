#include "mario_shared_slots.h"

#include <string.h>

#include "archives/item_name_static/item_name_static.h"
#include "mario_page.h"
#include "z64items.h"

typedef struct SharedSlot {
    const char* key;
    uint8_t inventorySlot;
    uint8_t icon;
    const char* nameTexture;
    const char* pauseText;
} SharedSlot;

#define BOTTLE(index)                                                                                     \
    { "mario_mask.bottle_" #index, SLOT_BOTTLE_##index, ITEM_BOTTLE, gItemNameEmptyBottleENGTex,          \
      "%rBottle&%wMario shares Link's bottles. Use it&with %y\xB2%w." }

// In the same cells as on the game's own page, which the Mario page mirrors.
static const SharedSlot kSharedSlots[] = {
    { "mario_mask.ocarina", SLOT_OCARINA, ITEM_OCARINA_OF_TIME, gItemNameOcarinaOfTimeENGTex,
      "%rOcarina of Time&%wMario plays Link's ocarina with %y\xB2%w." },
    BOTTLE(1),
    BOTTLE(2),
    BOTTLE(3),
    BOTTLE(4),
    BOTTLE(5),
    BOTTLE(6),
};

static const SOHModApi* sApi;
static uint8_t sShownItems[ARRAY_COUNT(kSharedSlots)];

static uint8_t GetHeldItem(const SharedSlot* shared) {
    return gSaveContext.save.saveInfo.inventory.items[shared->inventorySlot];
}

void MarioSharedSlots_Register(const SOHModApi* api) {
    sApi = api;
    for (int32_t index = 0; index < ARRAY_COUNT(kSharedSlots); index++) {
        const SharedSlot* shared = &kSharedSlots[index];
        SOHCustomItemDefinition item =
            Z64Items_Define(shared->key, (const char*)gItemIcons[shared->icon], shared->nameTexture);

        item.presentationFlags = S2H_ITEM_HIDE_FROM_SAVE_EDITOR;
        Z64Items_SetButtons(&item, SOH_CUSTOM_ITEM_C_BUTTON);
        Z64Items_SetPauseText(&item, shared->pauseText);
        Z64Items_Register(api, &item);
        MarioPage_Place(api, shared->key, shared->inventorySlot);
        sShownItems[index] = ITEM_NONE;
    }
}

static void ShowHeldItem(int32_t index) {
    const SharedSlot* shared = &kSharedSlots[index];
    const uint8_t held = GetHeldItem(shared);
    const bool isHeld = held != ITEM_NONE;

    if (sApi->IsCustomItemOwned(shared->key) != isHeld) {
        sApi->SetCustomItemOwned(shared->key, isHeld);
    }
    if (isHeld && held != sShownItems[index]) {
        sApi->SetCustomItemIconPath(shared->key, (const char*)gItemIcons[held]);
        sShownItems[index] = held;
    }
}

// One button per inventory slot, as the game keeps it: two would duplicate a bottle's contents.
static void ClearOtherButtons(PlayState* play, uint8_t kept, uint8_t inventorySlot) {
    for (uint8_t button = EQUIP_SLOT_C_LEFT; button <= EQUIP_SLOT_C_RIGHT; button++) {
        if (button == kept || C_SLOT_EQUIP(0, button) != inventorySlot || sApi->GetEquippedCustomItem(button) != NULL) {
            continue;
        }
        BUTTON_ITEM_EQUIP(0, button) = ITEM_NONE;
        C_SLOT_EQUIP(0, button) = SLOT_NONE;
        Interface_LoadItemIconImpl(play, button);
    }
}

// The real item takes the button, so the game's own bottle and ocarina code finds it there.
static void EquipRealItem(PlayState* play, uint8_t button, const SharedSlot* shared) {
    sApi->UnequipCustomItem(button);
    ClearOtherButtons(play, button, shared->inventorySlot);
    BUTTON_ITEM_EQUIP(0, button) = GetHeldItem(shared);
    C_SLOT_EQUIP(0, button) = shared->inventorySlot;
    Interface_LoadItemIconImpl(play, button);
}

static void SwapEquippedEntry(PlayState* play, uint8_t button) {
    const char* equipped = sApi->GetEquippedCustomItem(button);

    for (int32_t index = 0; equipped != NULL && index < ARRAY_COUNT(kSharedSlots); index++) {
        if (strcmp(equipped, kSharedSlots[index].key) == 0) {
            EquipRealItem(play, button, &kSharedSlots[index]);
            return;
        }
    }
}

void MarioSharedSlots_Update(PlayState* play) {
    if (play == NULL || gSaveContext.gameMode != GAMEMODE_NORMAL) {
        return;
    }
    for (int32_t index = 0; index < ARRAY_COUNT(kSharedSlots); index++) {
        ShowHeldItem(index);
    }
    for (uint8_t button = EQUIP_SLOT_C_LEFT; button <= EQUIP_SLOT_C_RIGHT; button++) {
        SwapEquippedEntry(play, button);
    }
}
