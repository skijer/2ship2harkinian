#include "rayman_takeover.h"

#include <stdarg.h>

#include "rayman_items.h"

static bool sHasTakeoverChosen;

// GameInteractor_Should runs host VB hooks (the takeover's choice) before any mod's, so from here on a handler is tried
// by Link's own action func, not by the takeover.
static void NoteTakeoverChoice(bool* should, va_list args) {
    va_list copy;

    va_copy(copy, args);

    Player* player = va_arg(copy, Player*);

    va_end(copy);
    if (gPlayState == NULL || player != GET_PLAYER(gPlayState)) {
        return;
    }
    sHasTakeoverChosen = true;
    RaymanItems_ResolveActionFunc(should);
}

static void ForgetChoice(Player* player) {
    sHasTakeoverChosen = false;
}

// The takeover's own try of the ladder handler would restart a climb underway and freeze Link; claiming it lets the
// climb run on, while the action funcs' lists (a dismount ending) keep their vanilla answer.
int32_t RaymanTakeover_KeepLadderGoing(PlayState* play, Player* player) {
    if (!sHasTakeoverChosen && (player->stateFlags1 & PLAYER_STATE1_200000)) {
        return SOH_FORM_ACTION_STARTED;
    }
    return SOH_FORM_ACTION_VANILLA;
}

// Rayman 2 has no automatic climb: against a high wall Rayman stays put, and reaches a ledge only by jumping to it.
int32_t RaymanTakeover_RefuseLedgeClimb(PlayState* play, Player* player) {
    return SOH_FORM_ACTION_BLOCKED;
}

// A closing textbox's talk partner stays Link's until his update ends, and a talk it offered by touch (a Poe's soul)
// would reopen the same text there if the takeover tried its handlers before then.
int32_t RaymanTakeover_WaitForTextboxToClose(PlayState* play, Player* player) {
    if (Message_GetState(&play->msgCtx) != TEXT_STATE_NONE) {
        return SOH_FORM_ACTION_BLOCKED;
    }
    return SOH_FORM_ACTION_VANILLA;
}

void RaymanTakeover_Register(const SOHModApi* api) {
    SOH_REGISTER_HOOK(api, OnPlayerUpdate, ForgetChoice);
    if (SOH_MOD_API_HAS(api, RegisterVB)) {
        api->RegisterVB(VB_EXECUTE_PLAYER_ACTION_FUNC, NoteTakeoverChoice);
    }
}
