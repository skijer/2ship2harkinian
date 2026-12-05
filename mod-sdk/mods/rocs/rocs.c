#include <math.h>
#include <string.h>

#include "z64items.h"

#include "align_asset_macro.h"
#include "functions.h"
#include "macros.h"
#include "variables.h"

#define ROCS_FEATHER_KEY "nei.rocs_feather"
#define ROCS_CAPE_KEY "nei.rocs_cape"
#define ROCS_PROGRESSIVE_KEY "nei.progressive_rocs"
#define SHIP_FEATHER_KEY "oot.rocs_feather"
#define SHIP_FEATHER_OPTION "oot.rocs_feather"
#define SHIP_FEATHER_VELOCITY 7.5f
#define SHIP_FEATHER_FORWARD_SPEED 5.0f
#define ROCS_JUMP_VELOCITY 11.0f
#define ROCS_WATER_JUMP_VELOCITY 5.5f
#define ROCS_GORON_BALL_JUMP_VELOCITY 18.0f
#define ROCS_PLAYER_SCALE 0.01f
#define ROCS_FEATHER_GIVE_SCALE 0.5f
#define ROCS_CAPE_GIVE_SCALE 0.6f

#define ROCS_BLOCKING_STATES                                                                                  \
    (PLAYER_STATE1_DEAD | PLAYER_STATE1_TALKING | PLAYER_STATE1_4 | PLAYER_STATE1_2000 | PLAYER_STATE1_4000 | \
     PLAYER_STATE1_200000 | PLAYER_STATE1_800000 | PLAYER_STATE1_CARRYING_ACTOR)

static const ALIGN_ASSET(2) char sFeatherIconTex[] = "__OTR__textures/icon_item_custom/gItemIconRocsFeatherTex";
static const ALIGN_ASSET(2) char sFeatherNameTex[] = "__OTR__textures/item_name_custom/gRocsFeatherNameTex";
static const ALIGN_ASSET(2) char sCapeIconTex[] = "__OTR__textures/icon_item_custom/gItemIconRocsCapeTex";
static const ALIGN_ASSET(2) char sCapeNameTex[] = "__OTR__textures/item_name_custom/gRocsCapeNameTex";
static const ALIGN_ASSET(2) char sFeatherDL[] = "__OTR__objects/object_nei_rocs_feather/rocs_feather_dl";
static const ALIGN_ASSET(2) char sCapeDL[] = "__OTR__objects/object_nei_rocs_cape/rocs_cape_mesh_dl";
static const ALIGN_ASSET(2) char sJumpAnim[] = "__OTR__objects/object_nei_rocs/gPlayerAnim_nei_rocs_jump";
static const ALIGN_ASSET(2) char sAirJumpAnim[] = "__OTR__objects/object_nei_rocs/gPlayerAnim_nei_rocs_front_flip";
static const ALIGN_ASSET(2) char sShipFeatherIconTex[] = "__OTR__textures/icon_item_custom/gItemIconOotRocsFeatherTex";
static const ALIGN_ASSET(2) char sShipFeatherDL[] = "__OTR__objects/object_nei_oot_rocs_feather/gGiRocsFeatherDL";

static const u16 sItemButtons[S2H_ITEM_BUTTON_COUNT] = { BTN_B,      BTN_CLEFT, BTN_CDOWN, BTN_CRIGHT, 0,
                                                         BTN_DRIGHT, BTN_DLEFT, BTN_DDOWN, BTN_DUP };

static const char* const sRequiredHooks[] = { "OnPlayerUpdate", "OnResolveCustomGetItem" };
static const S2HModRequirements sRequirements = { sizeof(S2HModRequirements), sRequiredHooks,
                                                  ARRAY_COUNT(sRequiredHooks) };

static const S2HModApi* sApi;
static bool sHasDoubleJumped;
static bool sHasUsedShipFeather;
static u32 sGroundJumpFrame;

void func_80834D50(PlayState* play, Player* player, PlayerAnimationHeader* anim, f32 speed, u16 sfxId);
void func_80834CD0(Player* player, f32 velocity, u16 sfxId);

static bool IsOwned(const char* key) {
    return sApi->IsCustomItemOwned(key);
}

static bool IsEquippedOn(u8 button, const char* key) {
    const char* equipped = sApi->GetEquippedCustomItem(button);
    return equipped != NULL && strcmp(equipped, key) == 0;
}

static bool IsAimingFirstPerson(Player* player) {
    return player->unk_AA5 >= PLAYER_UNKAA5_1 && player->unk_AA5 <= PLAYER_UNKAA5_3;
}

static bool IsGoronBall(Player* player) {
    return player->transformation == PLAYER_FORM_GORON && (player->stateFlags3 & PLAYER_STATE3_1000) != 0;
}

static bool IsPlayerBlocked(PlayState* play, Player* player) {
    return (player->stateFlags1 & ROCS_BLOCKING_STATES) != 0 || Player_InCsMode(play) || IsAimingFirstPerson(player);
}

static void SpawnSparkles(Player* player, PlayState* play) {
    Vec3f zero = { 0.0f, 0.0f, 0.0f };
    Color_RGBA8 prim = { 255, 255, 200, 255 };
    Color_RGBA8 env = { 200, 200, 100, 0 };

    for (s32 i = 0; i < 5; i++) {
        s16 angle = (s16)(Rand_ZeroOne() * 0xFFFF);
        f32 distance = 5.0f + Rand_ZeroOne() * 5.0f;
        Vec3f pos = { player->actor.world.pos.x + Math_SinS(angle) * distance, player->actor.world.pos.y + 5.0f,
                      player->actor.world.pos.z + Math_CosS(angle) * distance };

        EffectSsKirakira_SpawnSmall(play, &pos, &zero, &zero, &prim, &env);
    }
}

static void SpawnDoubleJumpShockwave(Player* player, PlayState* play) {
    Vec3f zero = { 0.0f, 0.0f, 0.0f };
    Vec3f pos = { player->actor.world.pos.x, player->actor.floorHeight + 2.0f, player->actor.world.pos.z };

    EffectSsBlast_SpawnWhiteCustomScale(play, &pos, &zero, &zero, 60, 150, 8);
}

static void KeepLedgesGrabbable(Player* player) {
    player->stateFlags2 &= ~PLAYER_STATE2_80000;
}

// Gravity does not follow Link's size, so the launch scales with the square root to keep the height in proportion.
static f32 ScaleToLinkSize(Player* player, f32 velocity) {
    return velocity * sqrtf(player->actor.scale.y / ROCS_PLAYER_SCALE);
}

static void Jump(Player* player, PlayState* play, const char* animation) {
    func_80834D50(play, player, (PlayerAnimationHeader*)animation, ScaleToLinkSize(player, ROCS_JUMP_VELOCITY),
                  NA_SE_VO_LI_AUTO_JUMP);
    KeepLedgesGrabbable(player);
    SpawnSparkles(player, play);
}

static bool CanJumpFromGround(Player* player, PlayState* play) {
    return sApi->GetActiveForm() == NULL && (player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) &&
           !IsGoronBall(player) && !IsPlayerBlocked(play, player);
}

static void JumpFromGround(PlayState* play, Player* player) {
    sHasDoubleJumped = false;
    sGroundJumpFrame = play->state.frames;
    Jump(player, play, sJumpAnim);
}

// Ship's feather lifts Link once per fall, from the ground or in midair, and carries him a little forward.
static bool CanUseShipFeather(Player* player, PlayState* play) {
    return sApi->GetActiveForm() == NULL && !sHasUsedShipFeather && !IsGoronBall(player) &&
           !IsPlayerBlocked(play, player);
}

static void UseShipFeather(PlayState* play, Player* player) {
    sHasUsedShipFeather = true;
    func_80834D50(play, player, (PlayerAnimationHeader*)sJumpAnim, ScaleToLinkSize(player, SHIP_FEATHER_VELOCITY),
                  NA_SE_VO_LI_AUTO_JUMP);
    player->speedXZ = SHIP_FEATHER_FORWARD_SPEED;
    player->actor.world.rot.y = player->yaw = player->actor.shape.rot.y;
    KeepLedgesGrabbable(player);
    Player_PlaySfx(player, NA_SE_PL_SKIP);
    SpawnSparkles(player, play);
}

static s32 FindEquippedTier(const char** key) {
    for (u8 button = 0; button < S2H_ITEM_BUTTON_COUNT; button++) {
        if (IsEquippedOn(button, ROCS_CAPE_KEY)) {
            *key = ROCS_CAPE_KEY;
            return button;
        }
        if (IsEquippedOn(button, ROCS_FEATHER_KEY)) {
            *key = ROCS_FEATHER_KEY;
            return button;
        }
    }
    return -1;
}

static bool IsItemButtonPressed(PlayState* play, s32 button) {
    return button >= 0 && (play->state.input[0].press.button & sItemButtons[button]) != 0;
}

static s32 FindEquippedButton(const char* key) {
    for (u8 button = 0; button < S2H_ITEM_BUTTON_COUNT; button++) {
        if (IsEquippedOn(button, key)) {
            return button;
        }
    }
    return -1;
}

static bool IsRolling(Player* player) {
    return (player->stateFlags3 & PLAYER_STATE3_8000000) != 0;
}

// Rolls never read the item buttons, so these presses never reach the registry's own form check.
static bool IsFeatherPressed(PlayState* play, s32 button, const char* key) {
    return IsItemButtonPressed(play, button) && sApi->IsCustomItemFormAllowed(key);
}

static void JumpOutOfRoll(Player* player, PlayState* play) {
    const char* tier = NULL;

    if (!IsRolling(player)) {
        return;
    }
    if (IsFeatherPressed(play, FindEquippedTier(&tier), tier) && CanJumpFromGround(player, play)) {
        JumpFromGround(play, player);
        return;
    }
    if (IsFeatherPressed(play, FindEquippedButton(SHIP_FEATHER_KEY), SHIP_FEATHER_KEY) &&
        CanUseShipFeather(player, play)) {
        UseShipFeather(play, player);
    }
}

// A jump action would uncurl Goron, so only the ball is lifted; it must also leave the ground, or the grounded
// ball rewrites its vertical speed from the slope on the next frame.
static void BounceGoronBall(Player* player, PlayState* play) {
    func_80834CD0(player, ScaleToLinkSize(player, ROCS_GORON_BALL_JUMP_VELOCITY), NA_SE_NONE);
    Player_PlaySfx(player, NA_SE_PL_GORON_BALLJUMP);
    SpawnSparkles(player, play);
}

static void BounceGoronBallWithTier(Player* player, PlayState* play, const char* tier, bool isGrounded) {
    if (isGrounded) {
        sGroundJumpFrame = play->state.frames;
        BounceGoronBall(player, play);
        return;
    }
    if (strcmp(tier, ROCS_CAPE_KEY) != 0 || sHasDoubleJumped || play->state.frames == sGroundJumpFrame) {
        return;
    }
    sHasDoubleJumped = true;
    BounceGoronBall(player, play);
    SpawnDoubleJumpShockwave(player, play);
}

static void JumpAsGoronBall(Player* player, PlayState* play, bool isGrounded) {
    const char* tier = NULL;

    if (IsPlayerBlocked(play, player)) {
        return;
    }
    if (IsItemButtonPressed(play, FindEquippedTier(&tier))) {
        BounceGoronBallWithTier(player, play, tier, isGrounded);
        return;
    }
    if (IsItemButtonPressed(play, FindEquippedButton(SHIP_FEATHER_KEY)) && !sHasUsedShipFeather) {
        sHasUsedShipFeather = true;
        BounceGoronBall(player, play);
    }
}

static void JumpFromAirOrWater(Player* player, PlayState* play) {
    const char* tier = NULL;
    s32 button = FindEquippedTier(&tier);

    if (!IsItemButtonPressed(play, button) || play->state.frames == sGroundJumpFrame || IsPlayerBlocked(play, player)) {
        return;
    }
    if (player->stateFlags1 & PLAYER_STATE1_8000000) {
        player->actor.velocity.y = ScaleToLinkSize(player, ROCS_WATER_JUMP_VELOCITY);
        Player_PlaySfx(player, NA_SE_PL_SKIP);
        SpawnSparkles(player, play);
        return;
    }
    if (strcmp(tier, ROCS_CAPE_KEY) != 0 || sHasDoubleJumped) {
        return;
    }
    sHasDoubleJumped = true;
    Jump(player, play, sAirJumpAnim);
    SpawnDoubleJumpShockwave(player, play);
}

static void UpgradeFeatherToCape(void) {
    if (!IsOwned(ROCS_CAPE_KEY) || !IsOwned(ROCS_FEATHER_KEY)) {
        return;
    }
    for (u8 button = 0; button < S2H_ITEM_BUTTON_COUNT; button++) {
        if (IsEquippedOn(button, ROCS_FEATHER_KEY)) {
            sApi->EquipCustomItem(button, ROCS_CAPE_KEY);
        }
    }
    sApi->SetCustomItemOwned(ROCS_FEATHER_KEY, false);
}

static void UpdateRocs(Player* player) {
    PlayState* play = gPlayState;

    if (play == NULL) {
        return;
    }
    UpgradeFeatherToCape();
    bool isGrounded = (player->actor.bgCheckFlags & BGCHECKFLAG_GROUND) != 0;
    bool isInCustomForm = sApi->GetActiveForm() != NULL;
    if (isInCustomForm || isGrounded) {
        sHasDoubleJumped = false;
        sHasUsedShipFeather = false;
    }
    if (isInCustomForm) {
        return;
    }
    if (IsGoronBall(player)) {
        JumpAsGoronBall(player, play, isGrounded);
        return;
    }
    if (isGrounded) {
        JumpOutOfRoll(player, play);
        return;
    }
    JumpFromAirOrWater(player, play);
}

static bool HasAnyTier(void) {
    return IsOwned(ROCS_FEATHER_KEY) || IsOwned(ROCS_CAPE_KEY);
}

static const char* FindNextTier(void) {
    return HasAnyTier() ? ROCS_CAPE_KEY : ROCS_FEATHER_KEY;
}

static void ResolveProgressive(Actor* actor, PlayState* play, S2HGetItemEntry* entry, const char** key) {
    if (key == NULL || *key == NULL || strcmp(*key, ROCS_PROGRESSIVE_KEY) != 0) {
        return;
    }
    *key = FindNextTier();
}

static void ReceiveProgressive(const char* key) {
    sApi->SetCustomItemOwned(FindNextTier(), true);
    sApi->SetCustomItemOwned(ROCS_PROGRESSIVE_KEY, false);
}

static void DrawSpinningModel(PlayState* play, const char* displayList, f32 scale) {
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL25_Opa(play->state.gfxCtx);
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    Matrix_RotateYF((s16)(play->gameplayFrames * 2) * 0.01f, MTXMODE_APPLY);
    MATRIX_FINALIZE_AND_LOAD(POLY_OPA_DISP++, play->state.gfxCtx);
    gSPDisplayList(POLY_OPA_DISP++, (Gfx*)displayList);
    CLOSE_DISPS(play->state.gfxCtx);
}

static void DrawFeather(PlayState* play, S2HGetItemEntry* getItemEntry) {
    DrawSpinningModel(play, sFeatherDL, ROCS_FEATHER_GIVE_SCALE);
}

static void DrawCape(PlayState* play, S2HGetItemEntry* getItemEntry) {
    DrawSpinningModel(play, sCapeDL, ROCS_CAPE_GIVE_SCALE);
}

static void DrawShipFeather(PlayState* play, S2HGetItemEntry* getItemEntry) {
    if (!sApi->HasResource(sShipFeatherDL)) {
        DrawFeather(play, getItemEntry);
        return;
    }
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL25_Xlu(play->state.gfxCtx);
    MATRIX_FINALIZE_AND_LOAD(POLY_XLU_DISP++, play->state.gfxCtx);
    gSPDisplayList(POLY_XLU_DISP++, (Gfx*)sShipFeatherDL);
    CLOSE_DISPS(play->state.gfxCtx);
}

static void DrawProgressive(PlayState* play, S2HGetItemEntry* getItemEntry) {
    if (HasAnyTier()) {
        DrawCape(play, getItemEntry);
        return;
    }
    DrawFeather(play, getItemEntry);
}

static const S2HCustomItemRandomizer sProgressiveRandomizer = {
    sizeof(S2HCustomItemRandomizer),
    S2H_CUSTOM_ITEM_RANDO_PROGRESSIVE,
    S2H_CUSTOM_ITEM_TYPE_ITEM,
    0,
    2,
    ROCS_PROGRESSIVE_KEY,
    ROCS_PROGRESSIVE_KEY,
    "",
};

static const S2HCustomItemRandomizer sShipFeatherRandomizer = {
    .structSize = sizeof(S2HCustomItemRandomizer),
    .flags = S2H_CUSTOM_ITEM_RANDO_ADVANCEMENT,
    .type = S2H_CUSTOM_ITEM_TYPE_ITEM,
    .poolCount = 1,
    .logicKey = SHIP_FEATHER_KEY,
    .hintKey = SHIP_FEATHER_KEY,
    .poolModeOption = SHIP_FEATHER_OPTION,
    .poolModeValue = 1,
};

static const char* const sOffOn[] = { "Off", "On" };

static const S2HModRandoOption sShipFeatherOption = {
    sizeof(S2HModRandoOption),
    SHIP_FEATHER_OPTION,
    "Shuffle Roc's Feather",
    "Adds Ocarina of Time's Roc's Feather: one jump each time Link leaves the ground, even in midair.",
    sOffOn,
    2,
    0,
    S2H_MOD_RANDO_WIDGET_COMBOBOX,
};

static bool RegisterShipFeather(void) {
    S2HCustomItemDefinition feather = Z64Items_Define(SHIP_FEATHER_KEY, sShipFeatherIconTex, NULL);
    feather.displayName = "Roc's Feather (OoT)";
    Z64Items_SetTextbox(&feather, "You got %rRoc's Feather%w!&Press %y\xB2%w to jump once,&even in midair.");
    Z64Items_SetPauseText(&feather, "%rRoc's Feather&%wPress %y\xB2%w to jump once each&time you leave the ground.");
    Z64Items_SetButtons(&feather, S2H_CUSTOM_ITEM_C_BUTTON | S2H_CUSTOM_ITEM_DPAD);
    Z64Items_SetForms(&feather, S2H_CUSTOM_ITEM_FORM_BIT(PLAYER_FORM_HUMAN));
    Z64Items_SetPlacement(&feather, 0, 0, 2);
    Z64Items_SetCanUse(&feather, CanUseShipFeather);
    Z64Items_SetAction(&feather, UseShipFeather, NULL);
    feather.flags |= S2H_CUSTOM_ITEM_INSTANT;
    feather.getItemEntry.drawFunc = DrawShipFeather;
    Z64Items_SetLogic(&feather, &sShipFeatherRandomizer);
    if (S2H_MOD_API_HAS(sApi, RegisterRandoOption)) {
        sApi->RegisterRandoOption(&sShipFeatherOption);
    }
    return Z64Items_Register(sApi, &feather);
}

static bool RegisterProgressive(void) {
    S2HCustomItemDefinition progressive = Z64Items_Define(ROCS_PROGRESSIVE_KEY, sFeatherIconTex, sFeatherNameTex);

    progressive.displayName = "Progressive Roc's Feather";
    progressive.presentationFlags |= S2H_ITEM_HIDE_FROM_SAVE_EDITOR | S2H_ITEM_HIDE_FROM_KALEIDO;
    progressive.getItemEntry.drawFunc = DrawProgressive;
    progressive.onReceive = ReceiveProgressive;
    Z64Items_SetLogic(&progressive, &sProgressiveRandomizer);
    return Z64Items_Register(sApi, &progressive);
}

static bool RegisterTier(S2HCustomItemDefinition* tier, S2HGetItemDrawFunc draw, int32_t wheelPriority) {
    Z64Items_SetButtons(tier, S2H_CUSTOM_ITEM_C_BUTTON | S2H_CUSTOM_ITEM_DPAD);
    Z64Items_SetForms(tier, S2H_CUSTOM_ITEM_FORM_BIT(PLAYER_FORM_HUMAN));
    Z64Items_SetPlacement(tier, 0, 0, wheelPriority);
    Z64Items_SetCanUse(tier, CanJumpFromGround);
    Z64Items_SetAction(tier, JumpFromGround, NULL);
    tier->flags |= S2H_CUSTOM_ITEM_INSTANT;
    tier->getItemEntry.drawFunc = draw;
    return Z64Items_Register(sApi, tier);
}

S2H_MOD_EXPORT void ModSetApi(const S2HModApi* api) {
    sApi = api;
}

S2H_MOD_EXPORT const S2HModRequirements* ModGetRequirements(void) {
    return &sRequirements;
}

S2H_MOD_EXPORT void ModInit(void) {
    if (!S2H_MOD_API_HAS(sApi, SetCustomItemOwned) || !S2H_MOD_API_HAS(sApi, RegisterCustomItem)) {
        return;
    }

    S2HCustomItemDefinition feather = Z64Items_Define(ROCS_FEATHER_KEY, sFeatherIconTex, sFeatherNameTex);
    Z64Items_SetTextbox(&feather, "You got %rRoc's Feather%w!&A plume of the giant bird Roc,&light as the wind "
                                  "itself.^"
                                  "Press %y\xB2%w to leap higher than&any run-up could carry you,&or to hop up out of "
                                  "the %bwater%w.");
    Z64Items_SetPauseText(&feather, "%rRoc's Feather&%wPress %y\xB2%w to jump, or to hop up&out of the water.");

    S2HCustomItemDefinition cape = Z64Items_Define(ROCS_CAPE_KEY, sCapeIconTex, sCapeNameTex);
    Z64Items_SetTextbox(&cape, "You got %rRoc's Cape%w!&Roc's feathers woven whole, so&the wind carries you twice.^"
                               "Press %y\xB2%w to jump, then %y\xB2%w again&in midair to ride the wind a&%gsecond "
                               "time%w, even as you fall.");
    Z64Items_SetPauseText(&cape, "%rRoc's Cape&%wPress %y\xB2%w to jump, again in midair&for a second jump.");

    if (!RegisterTier(&feather, DrawFeather, 0) || !RegisterTier(&cape, DrawCape, 1) || !RegisterProgressive() ||
        !RegisterShipFeather()) {
        return;
    }
    S2H_REGISTER_HOOK(sApi, OnPlayerUpdate, UpdateRocs);
    S2H_REGISTER_HOOK(sApi, OnResolveCustomGetItem, ResolveProgressive);
}
