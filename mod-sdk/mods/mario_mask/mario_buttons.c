#include "mario_buttons.h"

#include <string.h>

#include "mario_controls.h"
#include "mario_item.h"
#include "mario_native_items.h"
#include "mario_powers.h"

typedef struct ItemButton {
    uint16_t button;
    uint8_t itemButton;
} ItemButton;

static const ItemButton kItemButtons[] = {
    { BTN_CLEFT, 1 },
    { BTN_CDOWN, 2 },
    { BTN_CRIGHT, 3 },
    { BTN_DUP, MARIO_ITEM_BUTTON_DUP },
    { BTN_DDOWN, MARIO_ITEM_BUTTON_DDOWN },
    { BTN_DLEFT, MARIO_ITEM_BUTTON_DLEFT },
    { BTN_DRIGHT, MARIO_ITEM_BUTTON_DRIGHT },
};

static const SOHModApi* sApi;

void MarioButtons_Register(const SOHModApi* api) {
    sApi = api;
}

// Of the game's own items Mario only uses the ocarina and the bottles. The mask comes off with its own button,
// the transform button or from its page.
bool MarioButtons_Update(PlayState* play, Player* player) {
    const uint32_t pressed = play->state.input[0].press.button;

    if (pressed & MarioControls_GetTransformButton()) {
        sApi->SetActiveForm(NULL);
        return false;
    }
    for (int32_t index = 0; index < ARRAY_COUNT(kItemButtons); index++) {
        const ItemButton* entry = &kItemButtons[index];

        if (!(pressed & entry->button)) {
            continue;
        }

        const char* key = sApi->GetEquippedCustomItem(entry->itemButton);

        if (key != NULL && strcmp(key, MARIO_MASK_KEY) == 0) {
            sApi->SetActiveForm(NULL);
            return false;
        }
        if (key != NULL) {
            MarioPowers_Use(play, player, key);
        } else if (MarioNativeItems_Use(play, player, entry->itemButton)) {
            return false;
        }
    }
    return true;
}
