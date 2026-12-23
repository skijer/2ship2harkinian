#include "rayman_items.h"

#include <assert.h>

#include "rayman_body.h"
#include "rayman_emblem.h"
#include "rayman_parts.h"
#include "rayman_powerups.h"

#define FIRST_C_BUTTON 1
#define LAST_C_BUTTON 3
// A second of updates with a ranged item or a bottle idle in Link's hand puts it away.
#define IDLE_PUT_AWAY_UPDATES 20
// Player_UseItem only queues the item change; Link shows it as busy a few updates after the press.
#define START_GRACE_UPDATES 4
// A bow or Deku Nut ready (Player_InitBowOrDekuNutIA), first person, the item cutscenes (an item held up or shown, a
// bottle) and the held-item change.
#define LINK_USE_STATES1 (PLAYER_STATE1_8 | PLAYER_STATE1_100000 | PLAYER_STATE1_400 | PLAYER_STATE1_20000000)
#define LINK_USE_STATES3 (PLAYER_STATE3_START_CHANGING_HELD_ITEM | PLAYER_STATE3_FLYING_WITH_HOOKSHOT)

typedef enum ButtonUse {
    BUTTON_EMPTY,
    BUTTON_RAYMAN,
    BUTTON_ITEM,
    BUTTON_DISABLED,
    BUTTON_REFUSED,
} ButtonUse;

// z_player.c; functions.h declares none of them.
void Player_UseItem(PlayState* play, Player* player, ItemId item);
void func_80836988(Player* player, PlayState* play);
// Imported so its address is the host's, the one Link's actionFunc holds, not this DLL's thunk: the Deku Nut throw.
extern HOST_DATA void Player_Action_64(Player* player, PlayState* play);

static const uint16_t kCButtons[LAST_C_BUTTON + 1] = { 0, BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT };

static const SOHModApi* sApi;
static bool sIsLinkUsingItem;
static int32_t sIdleUpdates;
static int32_t sUpdatesSinceStart;

bool RaymanItems_IsLinkUsingItem(void) {
    return sIsLinkUsingItem;
}

static bool IsTransformationMask(uint8_t item) {
    return item == ITEM_MASK_DEKU || item == ITEM_MASK_GORON || item == ITEM_MASK_ZORA ||
           item == ITEM_MASK_FIERCE_DEITY;
}

// Every inventory item Link uses from C; the swords and shields after them are Rayman's fist.
static bool IsLinkItem(uint8_t item) {
    return item < ITEM_SWORD_KOKIRI && !IsTransformationMask(item);
}

static uint8_t GetButtonItem(uint8_t button) {
    return GET_CUR_FORM_BTN_ITEM(button);
}

// The emblem's own press, and a transformation mask's, end or start Rayman (rayman_emblem.c).
static ButtonUse GetButtonUse(uint8_t button) {
    const uint8_t item = GetButtonItem(button);
    const char* customKey = sApi->GetEquippedCustomItem(button);

    if (RaymanPowerups_GetReservedButtons() & kCButtons[button]) {
        return BUTTON_RAYMAN;
    }
    if (customKey != NULL) {
        return RaymanEmblem_IsEmblemKey(customKey) ? BUTTON_RAYMAN : BUTTON_REFUSED;
    }
    if (item == ITEM_NONE || IsTransformationMask(item)) {
        return BUTTON_EMPTY;
    }
    if (!IsLinkItem(item)) {
        return BUTTON_REFUSED;
    }
    return (gSaveContext.buttonStatus[button] == BTN_DISABLED) ? BUTTON_DISABLED : BUTTON_ITEM;
}

// The game draws an item it disables itself (in a shop, underwater) dimmed, as for Link.
static bool IsShownByGame(ButtonUse use) {
    return use == BUTTON_ITEM || use == BUTTON_DISABLED;
}

bool RaymanItems_IsGameIconShown(uint8_t button) {
    return button >= FIRST_C_BUTTON && button <= LAST_C_BUTTON && IsShownByGame(GetButtonUse(button));
}

static uint16_t GetItemButtons(void) {
    uint16_t buttons = 0;

    for (uint8_t button = FIRST_C_BUTTON; button <= LAST_C_BUTTON; button++) {
        if (GetButtonUse(button) == BUTTON_ITEM) {
            buttons |= kCButtons[button];
        }
    }
    return buttons;
}

static bool IsPlayingOcarina(const Player* player) {
    return (player->stateFlags2 & PLAYER_STATE2_USING_OCARINA) != 0;
}

// Link's items start at the Deku Stick; the swords and the fishing rod before it are never Rayman's.
static bool IsHoldingItem(const Player* player) {
    return player->heldItemAction >= PLAYER_IA_DEKU_STICK;
}

// unk_AA5 holds an item the action handlers start next (the ocarina, a bottle, the Pictograph Box, a mask).
static bool IsLinkBusy(const Player* player) {
    return IsHoldingItem(player) || (player->stateFlags1 & LINK_USE_STATES1) ||
           (player->stateFlags3 & LINK_USE_STATES3) || IsPlayingOcarina(player) || player->unk_AA5 != PLAYER_UNKAA5_0 ||
           player->actionFunc == Player_Action_64;
}

// In first person and on the ocarina Link reads A, B and R himself, to stop aiming or playing.
static bool IsLinkInCharge(const Player* player) {
    return (player->stateFlags1 & PLAYER_STATE1_100000) || IsPlayingOcarina(player);
}

// A swing, a hookshot flight or an item shown or drunk ends by itself; putting the item away would freeze it.
static bool IsLinkMidUse(const Player* player) {
    return player->meleeWeaponState != PLAYER_MELEE_WEAPON_STATE_0 ||
           (player->stateFlags1 & (PLAYER_STATE1_400 | PLAYER_STATE1_20000000)) ||
           (player->stateFlags3 & PLAYER_STATE3_FLYING_WITH_HOOKSHOT);
}

static void PassToLink(const Input* pad, Input* input, uint16_t buttons) {
    input->cur.button |= pad->cur.button & buttons;
    input->press.button |= pad->press.button & buttons;
}

// Link's B would draw his sword out of his aim; Rayman's B leaves the aim as A does.
static void LeaveToLink(const Player* player, const Input* pad, Input* input) {
    PassToLink(pad, input, BTN_A | BTN_R | GetItemButtons());
    if ((player->stateFlags1 & PLAYER_STATE1_100000) && (pad->press.button & BTN_B)) {
        input->press.button |= BTN_A;
        input->cur.button |= BTN_A;
    }
}

// Player_UseItem puts the item away at once, without the animated change, when the held item id is already gone.
static void PutAway(PlayState* play, Player* player) {
    sIsLinkUsingItem = false;
    if (player->heldItemAction == PLAYER_IA_NONE) {
        return;
    }
    player->heldItemId = ITEM_NONE;
    Player_UseItem(play, player, ITEM_NONE);
}

static bool IsAiming(const Player* player, const Input* pad) {
    return (player->stateFlags1 & (PLAYER_STATE1_8 | PLAYER_STATE1_100000)) ||
           (player->stateFlags3 & PLAYER_STATE3_START_CHANGING_HELD_ITEM) || player->focusActor != NULL ||
           (pad->cur.button & BTN_Z) || (pad->cur.button & GetItemButtons());
}

static bool HasThrownExplosive(const Player* player) {
    const bool isExplosive = player->heldItemAction == PLAYER_IA_BOMB || player->heldItemAction == PLAYER_IA_BOMBCHU ||
                             player->heldItemAction == PLAYER_IA_POWDER_KEG;

    return isExplosive && player->heldActor == NULL && !(player->stateFlags3 & PLAYER_STATE3_START_CHANGING_HELD_ITEM);
}

// Link walks about with a Deku Stick or the Great Fairy's Sword until Rayman puts it away.
static bool IsCarriedWeapon(const Player* player) {
    return player->heldItemAction == PLAYER_IA_DEKU_STICK || player->heldItemAction == PLAYER_IA_SWORD_TWO_HANDED;
}

static bool HasIdledLongEnough(const Player* player, const Input* pad) {
    if (IsCarriedWeapon(player) || IsAiming(player, pad)) {
        sIdleUpdates = 0;
        return false;
    }
    sIdleUpdates++;
    return sIdleUpdates >= IDLE_PUT_AWAY_UPDATES;
}

// Link swings the stick or sword with its own C button again; his B would draw his sword, so Rayman's A and B put
// items away.
static bool ShouldPutAway(const Player* player, const Input* pad) {
    if (pad->press.button & (BTN_A | BTN_B)) {
        return true;
    }
    return HasThrownExplosive(player) || HasIdledLongEnough(player, pad);
}

static void KeepUsingItem(PlayState* play, Player* player, const Input* pad, Input* input) {
    sUpdatesSinceStart++;
    if (!IsLinkBusy(player) && sUpdatesSinceStart > START_GRACE_UPDATES) {
        PutAway(play, player);
        return;
    }
    if (player->stateFlags1 & PLAYER_STATE1_CARRYING_ACTOR) {
        return;
    }
    if (IsLinkInCharge(player)) {
        LeaveToLink(player, pad, input);
        return;
    }
    if (IsLinkMidUse(player)) {
        sIdleUpdates = 0;
        PassToLink(pad, input, GetItemButtons());
        return;
    }
    if (ShouldPutAway(player, pad)) {
        PutAway(play, player);
        return;
    }
    if (play->interfaceCtx.aButtonDoAction == DO_ACTION_PUTAWAY) {
        input->cur.button &= ~BTN_A;
        input->press.button &= ~BTN_A;
    }
    PassToLink(pad, input, GetItemButtons());
}

static bool CanStartItem(const Player* player) {
    return RaymanBody_CanUseItem() && (player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) && !sApi->IsFormSuspended();
}

// Player_UseItem toggles these at once, with no move of Link's to wait for: the Lens and a mask human Link wears.
static bool IsWornAtOnce(uint8_t item) {
    return item == ITEM_LENS_OF_TRUTH || (item >= ITEM_MASK_TRUTH && item < ITEM_MASK_GIANT);
}

// Link's action func was frozen in whatever Rayman last left it; he starts the item from standing.
static void StartItem(PlayState* play, Player* player, uint8_t button, const Input* pad, Input* input) {
    const uint8_t item = GetButtonItem(button);

    if (!CanStartItem(player)) {
        return;
    }
    if (IsWornAtOnce(item)) {
        player->heldItemButton = button;
        Player_UseItem(play, player, item);
        return;
    }
    sIsLinkUsingItem = true;
    sIdleUpdates = 0;
    sUpdatesSinceStart = 0;
    func_80836988(player, play);
    PassToLink(pad, input, kCButtons[button]);
}

static void TryStartItem(PlayState* play, Player* player, const Input* pad, Input* input) {
    for (uint8_t button = FIRST_C_BUTTON; button <= LAST_C_BUTTON; button++) {
        if (!(pad->press.button & kCButtons[button])) {
            continue;
        }
        switch (GetButtonUse(button)) {
            case BUTTON_ITEM:
                StartItem(play, player, button, pad, input);
                return;
            case BUTTON_REFUSED:
                Audio_PlaySfx(NA_SE_SY_ERROR);
                return;
            case BUTTON_DISABLED:
                return;
            case BUTTON_EMPTY:
            case BUTTON_RAYMAN:
                break;
            default:
                assert(!"unknown button use");
                break;
        }
    }
}

void RaymanItems_RouteButtons(Player* player, Input* input) {
    PlayState* play = gPlayState;

    if (play == NULL || player != GET_PLAYER(play) || !sApi->IsFormActive(RAYMAN_FORM_KEY)) {
        sIsLinkUsingItem = false;
        return;
    }

    const Input* pad = &play->state.input[0];

    // The game can put Link into first person or on the ocarina by itself; he keeps the buttons to leave it.
    if (IsLinkInCharge(player)) {
        sIsLinkUsingItem = true;
    }
    if (sIsLinkUsingItem) {
        KeepUsingItem(play, player, pad, input);
    } else {
        TryStartItem(play, player, pad, input);
    }
}

void RaymanItems_ResolveActionFunc(bool* should) {
    if (sIsLinkUsingItem && sApi->IsFormActive(RAYMAN_FORM_KEY)) {
        *should = true;
    }
}

static void ForgetItem(s16 sceneId, s8 spawnNum) {
    sIsLinkUsingItem = false;
}

// In Link's first-person aim the camera sits in Rayman's head, so only his hands are drawn.
const RaymanPose* RaymanItems_ChooseDrawnPose(const Player* player, const RaymanPose* pose) {
    static RaymanPose sHands;

    if (!sIsLinkUsingItem || !(player->stateFlags1 & PLAYER_STATE1_100000)) {
        return pose;
    }
    sHands = *pose;
    for (uint32_t channel = 0; channel < sHands.channelCount; channel++) {
        const RaymanPartGroup group = RaymanParts_GetGroup(sHands.objectIndex[channel]);

        if (group != RAYMAN_PART_RIGHT_HAND && group != RAYMAN_PART_LEFT_HAND) {
            sHands.objectIndex[channel] = RAYMAN_NO_OBJECT;
        }
    }
    return &sHands;
}

void RaymanItems_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnSceneInit, ForgetItem);
}
