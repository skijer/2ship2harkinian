#include "mario_boosts.h"

#include "libsm64/libsm64.h"
#include "mario_body.h"
#include "mario_controls.h"
#include "mario_particles.h"
#include "mario_strike.h"

#define STAR_MAGIC_COST 12
#define STAR_FRAMES 300
#define STAR_SPARKLE_PERIOD 3
#define STAR_INVINCIBILITY (-20)
#define CAPE_LEAP_SPEED 92.0f
#define CAPE_FALL_SPEED (-10.0f)
#define BOO_MAGIC_FRAMES 80
#define POW_QUAKE_STRENGTH 6
#define POW_QUAKE_FRAMES 12
#define MARIO_BOO_LENS_KEY "nei.mario_mask.boo"

static const MarioBlow kStarTouch = { DMG_SWORD | DMG_GORON_PUNCH, 2, 30, 50 };
static const MarioBlow kPowStun = { DMG_DEKU_NUT, 0, 260, 80 };

static MarioStrike sStarStrike;
static MarioStrike sPowStrike;
static int16_t sStarTimer;
static bool sIsCapeOut;
static bool sIsBooActive;
static int16_t sBooMagicTimer;
static const SOHModApi* sApi;

static bool IsGrounded(void) {
    return !MarioBody_IsAirborne() && !(MarioBody_GetAction() & SM64_ACT_FLAG_SWIMMING);
}

bool MarioBoosts_UseStar(PlayState* play, Player* player) {
    if (sStarTimer > 0 || !MARIO_CONSUME_MAGIC(play, STAR_MAGIC_COST)) {
        return false;
    }
    sStarTimer = STAR_FRAMES;
    Player_PlaySfx(player, NA_SE_PL_MAGIC_SOUL_NORMAL);
    return true;
}

static void UpdateStar(PlayState* play, Player* player) {
    if (sStarTimer == 0) {
        return;
    }
    sStarTimer--;
    player->invincibilityTimer = STAR_INVINCIBILITY;
    MarioStrike_Set(play, player, &sStarStrike, &kStarTouch, player->actor.world.pos);
    if (sStarTimer % STAR_SPARKLE_PERIOD == 0) {
        MarioParticles_Emit(play, player, player->actor.world.pos, player->actor.shape.rot.y, SM64_PARTICLE_SPARKLES);
    }
}

bool MarioBoosts_UseCape(PlayState* play, Player* player) {
    const struct SM64MarioState* state = MarioBody_GetState();

    if (!IsGrounded() || !MarioBody_IsDriven()) {
        return false;
    }
    MarioBody_SetAction(SM64_ACT_TRIPLE_JUMP);
    MarioBody_SetVelocity((Vec3f){ state->velocity[0], CAPE_LEAP_SPEED, state->velocity[2] });
    sIsCapeOut = true;
    Player_PlaySfx(player, NA_SE_PL_SKIP);
    return true;
}

static void UpdateCape(PlayState* play) {
    const struct SM64MarioState* state = MarioBody_GetState();
    MarioBindings bindings;

    if (!sIsCapeOut) {
        return;
    }
    if (!MarioBody_IsAirborne() && state->velocity[1] <= 0.0f) {
        sIsCapeOut = false;
        return;
    }
    MarioControls_ReadBindings(&bindings);
    if ((play->state.input[0].cur.button & bindings.buttons[MARIO_ACTION_JUMP]) &&
        state->velocity[1] < CAPE_FALL_SPEED && state->action != SM64_ACT_GROUND_POUND) {
        MarioBody_SetVelocity((Vec3f){ state->velocity[0], CAPE_FALL_SPEED, state->velocity[2] });
    }
}

void MarioBoosts_SetApi(const SOHModApi* api) {
    sApi = api;
}

static void HoldBooLens(bool isActive) {
    if (!SOH_MOD_API_HAS(sApi, RequestLens)) {
        return;
    }
    if (isActive) {
        sApi->RequestLens(MARIO_BOO_LENS_KEY, true);
    } else {
        sApi->ReleaseLens(MARIO_BOO_LENS_KEY);
    }
}

static void SetBoo(PlayState* play, bool isActive) {
    sIsBooActive = isActive;
    sBooMagicTimer = BOO_MAGIC_FRAMES;
    HoldBooLens(isActive);
    Audio_PlaySfx(isActive ? NA_SE_SY_GLASSMODE_ON : NA_SE_SY_GLASSMODE_OFF);
}

bool MarioBoosts_UseBoo(PlayState* play, Player* player) {
    if (!sIsBooActive && gSaveContext.save.saveInfo.playerData.magic <= 0) {
        Audio_PlaySfx(NA_SE_SY_ERROR);
        return false;
    }
    SetBoo(play, !sIsBooActive);
    return true;
}

// The lens's own magic state ends it unless the Lens of Truth sits on a button, so the magic is spent here.
static void UpdateBoo(PlayState* play) {
    if (!sIsBooActive || Play_InCsMode(play)) {
        return;
    }
    if (--sBooMagicTimer > 0) {
        return;
    }
    sBooMagicTimer = BOO_MAGIC_FRAMES;
    if (!CHECK_WEEKEVENTREG(WEEKEVENTREG_DRANK_CHATEAU_ROMANI)) {
        gSaveContext.save.saveInfo.playerData.magic--;
    }
    if (gSaveContext.save.saveInfo.playerData.magic <= 0) {
        gSaveContext.save.saveInfo.playerData.magic = 0;
        SetBoo(play, false);
    }
}

bool MarioBoosts_UsePow(PlayState* play, Player* player) {
    Vec3f still = { 0.0f, 0.0f, 0.0f };
    Vec3f position = player->actor.world.pos;

    if (!IsGrounded() || AMMO(ITEM_DEKU_NUT) <= 0) {
        Audio_PlaySfx(NA_SE_SY_ERROR);
        return false;
    }
    Inventory_ChangeAmmo(ITEM_DEKU_NUT, -1);
    MarioStrike_Set(play, player, &sPowStrike, &kPowStun, position);
    EffectSsBlast_SpawnWhiteShockwave(play, &position, &still, &still);
    Actor_RequestQuake(play, POW_QUAKE_STRENGTH, POW_QUAKE_FRAMES);
    Player_PlaySfx(player, NA_SE_IT_HAMMER_HIT);
    return true;
}

void MarioBoosts_Update(PlayState* play, Player* player) {
    UpdateBoo(play);
    if (!MarioBody_IsDriven()) {
        return;
    }
    UpdateStar(play, player);
    UpdateCape(play);
}

void MarioBoosts_Reset(void) {
    sStarTimer = 0;
    sIsCapeOut = false;
    if (sIsBooActive) {
        HoldBooLens(false);
    }
    sIsBooActive = false;
}
