#include "mario_native_items.h"

#include <stdarg.h>

#include "mario_form.h"

void Player_UseItem(PlayState* play, Player* player, ItemId item);
void Player_InitItemActionWithAnim(PlayState* play, Player* player, PlayerItemAction itemAction);
s32 Player_ActionHandler_13(Player* player, PlayState* play);
s32 func_8083A6C0(PlayState* play, Player* player);
void Player_Action_68(Player* player, PlayState* play);

static const SOHModApi* sApi;

bool MarioNativeItems_IsBusy(Player* player) {
    return player->actionFunc == Player_Action_68;
}

// A takeover form pauses Link's actions, and the bottle swing is not among those the game lets through.
static void RunBottleSwing(bool* should, va_list args) {
    Player* player = va_arg(args, Player*);

    if (sApi->IsFormActive(MARIO_FORM_KEY) && player == GET_PLAYER(gPlayState) && MarioNativeItems_IsBusy(player)) {
        *should = true;
    }
}

void MarioNativeItems_Register(const SOHModApi* api) {
    sApi = api;
    api->RegisterVB(VB_EXECUTE_PLAYER_ACTION_FUNC, RunBottleSwing);
}

static bool IsOcarinaOrFilledBottle(uint8_t item) {
    return item == ITEM_OCARINA_OF_TIME || (item > ITEM_BOTTLE && item <= ITEM_OBABA_DRINK);
}

// The bottle goes straight to the hand: the change animation would wait on the actions the form pauses.
static bool SwingBottle(PlayState* play, Player* player) {
    player->heldItemId = ITEM_BOTTLE;
    Player_InitItemActionWithAnim(play, player, PLAYER_IA_BOTTLE_EMPTY);
    Player_UseItem(play, player, ITEM_BOTTLE);
    return func_8083A6C0(play, player);
}

bool MarioNativeItems_Use(PlayState* play, Player* player, uint8_t itemButton) {
    if (itemButton > EQUIP_SLOT_C_RIGHT || !(player->actor.bgCheckFlags & BGCHECKFLAG_GROUND)) {
        return false;
    }

    const uint8_t item = BUTTON_ITEM_EQUIP(0, itemButton);

    player->heldItemButton = itemButton;
    if (item == ITEM_BOTTLE) {
        return SwingBottle(play, player);
    }
    if (!IsOcarinaOrFilledBottle(item)) {
        return false;
    }
    Player_UseItem(play, player, item);
    return Player_ActionHandler_13(player, play);
}

bool MarioNativeItems_TakePicture(PlayState* play, Player* player) {
    if (!(player->actor.bgCheckFlags & BGCHECKFLAG_GROUND)) {
        return false;
    }
    Player_UseItem(play, player, ITEM_PICTOGRAPH_BOX);
    return Player_ActionHandler_13(player, play);
}
