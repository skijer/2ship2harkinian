#include "rayman_hud.h"

#include <stdarg.h>
#include <stdio.h>

#include <libultraship/bridge/consolevariablebridge.h>

#include "rayman_body.h"
#include "rayman_emblem.h"
#include "rayman_fist_tier.h"
#include "rayman_hud_label.h"
#include "rayman_items.h"
#include "rayman_powerups.h"

#define ICON_PATH_SIZE 96
#define DISABLED_ALPHA 70
#define B_BUTTON_INDEX 0
#define LAST_C_BUTTON_INDEX 3
#define NO_BUTTON_INDEX -1
#define DPAD_SIZE 32
// Where z_parameter.c draws its D-pad cross when D-pad items are on.
#define DPAD_X 271
#define DPAD_Y 55
#define DPAD_ITEMS_CVAR "gEnhancements.Dpad.DpadEquips"

// z_parameter.c's own draws and label load, which no header declares.
void Interface_DrawItemIconTexture(PlayState* play, TexturePtr texture, s16 button);
void Interface_Dpad_DrawItemIconTexture(PlayState* play, TexturePtr texture, s16 button);
void Interface_LoadAButtonDoActionLabel(InterfaceContext* interfaceCtx, u16 doAction, s16 slot);

static const ALIGN_ASSET(2) char sDpadTex[] = "__OTR__textures/parameter_static/gDPad";
static const ALIGN_ASSET(2) char sEmptyLabelTex[] = "__OTR__textures/virtual/gEmptyTexture";

typedef struct HudButton {
    bool isDpad;
    // A C button's EQUIP_SLOT_*, or a D-pad direction's EQUIP_SLOT_D_*.
    int8_t slot;
} HudButton;

static const HudButton kHudButtons[RAYMAN_BUTTON_COUNT] = {
    [RAYMAN_BUTTON_C_DOWN] = { false, EQUIP_SLOT_C_DOWN },   [RAYMAN_BUTTON_C_LEFT] = { false, EQUIP_SLOT_C_LEFT },
    [RAYMAN_BUTTON_C_RIGHT] = { false, EQUIP_SLOT_C_RIGHT }, [RAYMAN_BUTTON_C_UP] = { false, NO_BUTTON_INDEX },
    [RAYMAN_BUTTON_D_DOWN] = { true, EQUIP_SLOT_D_DOWN },    [RAYMAN_BUTTON_L] = { false, NO_BUTTON_INDEX },
    [RAYMAN_BUTTON_D_UP] = { true, EQUIP_SLOT_D_UP },        [RAYMAN_BUTTON_D_LEFT] = { true, EQUIP_SLOT_D_LEFT },
    [RAYMAN_BUTTON_D_RIGHT] = { true, EQUIP_SLOT_D_RIGHT },
};

static const SOHModApi* sApi;
static char sPowerupIconPaths[RAYMAN_POWERUP_COUNT][ICON_PATH_SIZE];
static const char* sShownLabel;
static bool sIsDrawingPowerup;

// The game offers Put Away for Tatl too while she is out (after an item, a talk); A would send her back, which is
// nothing Rayman does, so only an item in Link's hand makes it an interaction.
static bool IsItemInLinksHand(void) {
    const Player* player = (gPlayState != NULL) ? GET_PLAYER(gPlayState) : NULL;

    return player != NULL && player->heldItemAction >= PLAYER_IA_SWORD_MIN;
}

bool RaymanHud_IsInteraction(uint16_t doAction) {
    switch (doAction) {
        case DO_ACTION_CHECK:
        case DO_ACTION_ENTER:
        case DO_ACTION_OPEN:
        case DO_ACTION_DECIDE:
        case DO_ACTION_THROW:
        case DO_ACTION_CLIMB:
        case DO_ACTION_DROP:
        case DO_ACTION_SPEAK:
        case DO_ACTION_NEXT:
        case DO_ACTION_GRAB:
            return true;
        case DO_ACTION_PUTAWAY:
            return IsItemInLinksHand();
        default:
            return false;
    }
}

static bool IsRaymanOut(void) {
    return sApi->IsFormActive(RAYMAN_FORM_KEY);
}

static bool IsPauseClosed(const PlayState* play) {
    return play != NULL && play->pauseCtx.state == PAUSE_STATE_OFF;
}

static bool IsRaymanLabelShown(PlayState* play) {
    return IsRaymanOut() && !sApi->IsFormSuspended() && !RaymanItems_IsLinkUsingItem() && IsPauseClosed(play) &&
           !RaymanHud_IsInteraction(play->interfaceCtx.aButtonDoAction) &&
           Message_GetState(&play->msgCtx) == TEXT_STATE_NONE;
}

static const char* GetRaymanLabelTexture(void) {
    const RaymanActionLabel label = RaymanBody_GetActionLabel();

    return (label == RAYMAN_ACTION_NOTHING) ? sEmptyLabelTex : RaymanHudLabel_GetTexture(label);
}

// The A label flips as the game's does: the active label turns away, then the next one turns in.
static void StartActionLabelFlip(InterfaceContext* interfaceCtx) {
    interfaceCtx->aButtonState = A_BTN_STATE_CHANGE_1_UNPAUSED;
    interfaceCtx->aButtonRoll = 0.0f;
}

static void ReleaseActionLabel(InterfaceContext* interfaceCtx) {
    if (sShownLabel == NULL) {
        return;
    }
    sShownLabel = NULL;
    Interface_LoadAButtonDoActionLabel(interfaceCtx, interfaceCtx->aButtonDoAction, DO_ACTION_A_SLOT_NEXT);
    StartActionLabelFlip(interfaceCtx);
}

// A flip the game starts for its own non-interaction action would turn Rayman's label into itself.
static void CancelGameLabelFlip(InterfaceContext* interfaceCtx) {
    interfaceCtx->aButtonState = A_BTN_STATE_IDLE;
    interfaceCtx->aButtonRoll = 0.0f;
    interfaceCtx->aButtonDoActionDelayed = interfaceCtx->aButtonDoAction;
}

// Runs after every update and before the HUD draws, so the game's own label loads never reach the screen.
static void ShowRaymanActionLabel(void) {
    PlayState* play = gPlayState;

    if (play == NULL) {
        return;
    }

    InterfaceContext* interfaceCtx = &play->interfaceCtx;
    const char* texture = IsRaymanLabelShown(play) ? GetRaymanLabelTexture() : NULL;
    ActionLabel* label = &interfaceCtx->doActionSegment[DO_ACTION_SEG_A];

    if (texture == NULL) {
        ReleaseActionLabel(interfaceCtx);
        return;
    }
    if (texture != sShownLabel) {
        sShownLabel = texture;
        StartActionLabelFlip(interfaceCtx);
    } else if (interfaceCtx->aButtonDoActionDelayed != interfaceCtx->aButtonDoAction) {
        CancelGameLabelFlip(interfaceCtx);
    }
    label->subTex = (char*)texture;
    if (interfaceCtx->aButtonState == A_BTN_STATE_IDLE) {
        label->mainTex = (char*)texture;
    }
}

// The emblem stays on its button to call Link back, a transformation mask to end Rayman, and Link's items for Rayman to
// use; D-pad items wait for Link.
static bool IsGameIconShown(PlayState* play, u8 button, u16 item) {
    if (button > LAST_C_BUTTON_INDEX) {
        return false;
    }
    if (RaymanEmblem_IsEmblemKey(sApi->GetEquippedCustomItem(button)) || RaymanItems_IsGameIconShown(button)) {
        return true;
    }
    return item == ITEM_MASK_DEKU || item == ITEM_MASK_GORON || item == ITEM_MASK_ZORA ||
           item == ITEM_MASK_FIERCE_DEITY;
}

// The fist takes B in Link's sword's place; C and D-pad items wait for Link while the pause menu is closed.
static void ShowRaymanButtonIcons(PlayState* play, u8 button, u16 item, const char** iconPath) {
    if (!IsRaymanOut() || sIsDrawingPowerup) {
        return;
    }
    if (button == B_BUTTON_INDEX) {
        *iconPath = (const char*)RaymanFistTier_GetIcon(RaymanFistTier_Get());
        return;
    }
    if (IsPauseClosed(play) && !IsGameIconShown(play, button, item)) {
        *iconPath = NULL;
    }
}

// Ammo shows beside the C items Rayman uses; the D-pad's would sit beside his power-ups.
static void HideLinkAmmo(bool* should, va_list args) {
    va_list copy;

    va_copy(copy, args);

    const int button = va_arg(copy, int);
    va_arg(copy, int);
    const bool isDpad = va_arg(copy, int) != 0;

    va_end(copy);
    if (!IsRaymanOut() || !IsPauseClosed(gPlayState)) {
        return;
    }
    if (isDpad || !RaymanItems_IsGameIconShown((uint8_t)button)) {
        *should = false;
    }
}

static const HudButton* GetShownButton(RaymanPowerupId id) {
    const RaymanPowerupButton button = RaymanPowerups_GetButtonChoice(id);
    const RaymanPowerup* powerup = RaymanPowerups_Get(id);
    const bool isShown = button != RAYMAN_BUTTON_NONE && powerup->kind == RAYMAN_POWERUP_ACTIVE &&
                         powerup->icon.resource != NULL && RaymanPowerups_IsOwned(id);

    if (!isShown || kHudButtons[button].slot == NO_BUTTON_INDEX) {
        return NULL;
    }
    return &kHudButtons[button];
}

static const char* GetPowerupIconPath(RaymanPowerupId id) {
    char* path = sPowerupIconPaths[id];

    if (path[0] == '\0') {
        snprintf(path, ICON_PATH_SIZE, "__OTR__%s", RaymanPowerups_Get(id)->icon.resource);
    }
    return path;
}

// The game's own D-pad cross, which it draws itself only with D-pad items on.
static void DrawDpadCross(PlayState* play, uint8_t alpha) {
    OPEN_DISPS(play->state.gfxCtx);
    gDPPipeSync(OVERLAY_DISP++);
    gDPSetCombineMode(OVERLAY_DISP++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 255, 255, 255, alpha);
    gDPLoadTextureBlock(OVERLAY_DISP++, sDpadTex, G_IM_FMT_IA, G_IM_SIZ_16b, DPAD_SIZE, DPAD_SIZE, 0,
                        G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMIRROR | G_TX_WRAP, G_TX_NOMASK, G_TX_NOMASK, G_TX_NOLOD,
                        G_TX_NOLOD);
    gSPTextureRectangle(OVERLAY_DISP++, DPAD_X << 2, DPAD_Y << 2, (DPAD_X + DPAD_SIZE) << 2, (DPAD_Y + DPAD_SIZE) << 2,
                        G_TX_RENDERTILE, 0, 0, 1 << 10, 1 << 10);
    CLOSE_DISPS(play->state.gfxCtx);
}

// The icon draws ask OnInterfaceResolveButtonIcon for the button's icon, which would hide this one too.
static void DrawPowerupIcon(PlayState* play, RaymanPowerupId id, const HudButton* button, uint8_t hudAlpha) {
    const uint8_t alpha = RaymanPowerups_CanActivate(id) ? hudAlpha : MIN(hudAlpha, DISABLED_ALPHA);
    void* texture = (void*)GetPowerupIconPath(id);

    OPEN_DISPS(play->state.gfxCtx);
    gDPPipeSync(OVERLAY_DISP++);
    gDPSetCombineMode(OVERLAY_DISP++, G_CC_MODULATERGBA_PRIM, G_CC_MODULATERGBA_PRIM);
    gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 255, 255, 255, alpha);
    CLOSE_DISPS(play->state.gfxCtx);
    sIsDrawingPowerup = true;
    if (button->isDpad) {
        Interface_Dpad_DrawItemIconTexture(play, texture, button->slot);
    } else {
        Interface_DrawItemIconTexture(play, texture, button->slot);
    }
    sIsDrawingPowerup = false;
}

// Each owned active power-up on its button, as the game draws D-pad items; grayed while its button would do nothing.
static void DrawPowerupButtons(PlayState* play) {
    if (!IsRaymanOut() || !IsPauseClosed(play)) {
        return;
    }

    const uint8_t hudAlpha = MAX(play->interfaceCtx.aAlpha, play->interfaceCtx.bAlpha);

    if (hudAlpha == 0) {
        return;
    }

    const bool isDpadDrawn = CVarGetInteger(DPAD_ITEMS_CVAR, 0) != 0;
    const HudButton* buttons[RAYMAN_POWERUP_COUNT];
    bool hasDpadIcon = false;

    for (int32_t id = 0; id < RAYMAN_POWERUP_COUNT; id++) {
        buttons[id] = GetShownButton(id);
        hasDpadIcon |= buttons[id] != NULL && buttons[id]->isDpad;
    }
    Gfx_SetupDL39_Overlay(play->state.gfxCtx);
    if (hasDpadIcon && !isDpadDrawn) {
        DrawDpadCross(play, hudAlpha);
    }
    for (int32_t id = 0; id < RAYMAN_POWERUP_COUNT; id++) {
        if (buttons[id] != NULL) {
            DrawPowerupIcon(play, id, buttons[id], hudAlpha);
        }
    }
}

void RaymanHud_Register(const SOHModApi* api) {
    sApi = api;
    SOH_REGISTER_HOOK(api, OnInterfaceResolveButtonIcon, ShowRaymanButtonIcons);
    SOH_REGISTER_HOOK(api, OnInterfaceDrawEnd, DrawPowerupButtons);
    if (SOH_MOD_API_HAS(api, RegisterVBByName)) {
        api->RegisterVBByName("VB_DRAW_HUD_AMMO_COUNT", HideLinkAmmo);
    }
    SOH_REGISTER_HOOK(api, OnPlayDrawBegin, ShowRaymanActionLabel);
}
