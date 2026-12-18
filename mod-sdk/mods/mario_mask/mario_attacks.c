#include "mario_attacks.h"

#include <math.h>

#include "libsm64/libsm64.h"
#include "mario_body.h"
#include "mario_strike.h"

#define REACH 24.0f
#define STOMP_MARGIN 16.0f
#define STOMP_REACH 12.0f
#define STOMP_HEIGHT_MIN 20
#define STOMP_SAFE_FRAMES (-10)
#define HAMMER_FRAMES 14
#define HAMMER_PITCH_FIRST (-0x3000)
#define HAMMER_PITCH_STEP 0x900
#define BOX_VERTEX_COUNT 8

typedef struct Box {
    Vtx vertices[BOX_VERTEX_COUNT];
} Box;

static const MarioBlow kPunch = { DMG_SWORD | DMG_GORON_PUNCH, 1, 24, 40 };
static const MarioBlow kPound = { DMG_GORON_POUND | DMG_SWORD | DMG_GORON_PUNCH, 2, 45, 30 };
static const MarioBlow kStomp = { DMG_SWORD, 1, 20, 20 };
static const MarioBlow kHammer = { DMG_SWORD | DMG_GORON_PUNCH, 4, 36, 50 };

static MarioStrike sStrike;
static MarioStrike sStompStrike;
static uint32_t sAttackAction;
static int32_t sAttackAnimation;
static bool sHasConnected;
static int16_t sHammerTimer;

#define BOX_CORNER(x, y, z, shade, r, g, b) \
    { { { x, y, z }, 0, { 0, 0 }, { (r) * (shade) / 100, (g) * (shade) / 100, (b) * (shade) / 100, 255 } } }
#define BOX(x0, y0, z0, x1, y1, z1, r, g, b)                                                                   \
    {                                                                                                          \
        {                                                                                                      \
            BOX_CORNER(x0, y0, z0, 60, r, g, b), BOX_CORNER(x1, y0, z0, 70, r, g, b),                          \
                BOX_CORNER(x1, y1, z0, 90, r, g, b), BOX_CORNER(x0, y1, z0, 80, r, g, b),                      \
                BOX_CORNER(x0, y0, z1, 70, r, g, b), BOX_CORNER(x1, y0, z1, 80, r, g, b),                      \
                BOX_CORNER(x1, y1, z1, 100, r, g, b), BOX_CORNER(x0, y1, z1, 90, r, g, b)                      \
        }                                                                                                      \
    }

static Box sHandle = BOX(-2, -6, -2, 2, 30, 2, 150, 95, 45);
static Box sHead = BOX(-9, 26, -16, 9, 44, 16, 120, 125, 135);

static bool IsPounding(uint32_t action) {
    return action == SM64_ACT_GROUND_POUND || action == SM64_ACT_GROUND_POUND_LAND;
}

// The shell strikes on its own.
static bool IsAttacking(uint32_t action) {
    return ((action & SM64_ACT_FLAG_ATTACKING) && !(action & SM64_ACT_FLAG_RIDING_SHELL)) ||
           action == SM64_ACT_WATER_PUNCH;
}

// Each punch of the combo is the same action with another animation.
static void NoticeNewAttack(const struct SM64MarioState* state) {
    if (state->action == sAttackAction && state->animID == sAttackAnimation) {
        return;
    }
    sAttackAction = state->action;
    sAttackAnimation = state->animID;
    sHasConnected = false;
    MarioStrike_Clear(&sStrike);
}

static void StrikeWithMove(PlayState* play, Player* player, const struct SM64MarioState* state) {
    const int16_t yaw = player->actor.shape.rot.y;
    const bool isPound = IsPounding(state->action);
    Vec3f position = player->actor.world.pos;

    NoticeNewAttack(state);
    sHasConnected = sHasConnected || MarioStrike_HasConnected(&sStrike);
    if (!IsAttacking(state->action) || sHasConnected) {
        return;
    }
    if (!isPound) {
        position.x += Math_SinS(yaw) * REACH;
        position.z += Math_CosS(yaw) * REACH;
    }

    const MarioBlow* blow = isPound ? &kPound : (sHammerTimer > 0) ? &kHammer : &kPunch;

    MarioStrike_Set(play, player, &sStrike, blow, position);
}

static bool IsUnderMario(const Actor* enemy, const Vec3f* mario) {
    const float top = enemy->world.pos.y + MAX(enemy->colChkInfo.cylHeight, STOMP_HEIGHT_MIN);
    const float distance = hypotf(enemy->world.pos.x - mario->x, enemy->world.pos.z - mario->z);

    return distance < enemy->colChkInfo.cylRadius + STOMP_REACH && fabsf(mario->y - top) < STOMP_MARGIN;
}

static void StompEnemies(PlayState* play, Player* player, const struct SM64MarioState* state) {
    const Vec3f* mario = &player->actor.world.pos;

    if (!MarioBody_IsAirborne() || state->velocity[1] >= 0.0f || IsPounding(state->action)) {
        return;
    }
    for (Actor* enemy = play->actorCtx.actorLists[ACTORCAT_ENEMY].first; enemy != NULL; enemy = enemy->next) {
        if (enemy->update == NULL || !IsUnderMario(enemy, mario) ||
            !MarioBody_BounceOn(enemy->world.pos, MAX(enemy->colChkInfo.cylHeight, STOMP_HEIGHT_MIN))) {
            continue;
        }
        MarioStrike_Set(play, player, &sStompStrike, &kStomp,
                        (Vec3f){ mario->x, mario->y - STOMP_MARGIN, mario->z });
        player->invincibilityTimer = MIN(player->invincibilityTimer, STOMP_SAFE_FRAMES);
        return;
    }
}

void MarioAttacks_Update(PlayState* play, Player* player) {
    if (!MarioBody_IsDriven()) {
        MarioAttacks_Reset();
        return;
    }
    StrikeWithMove(play, player, MarioBody_GetState());
    StompEnemies(play, player, MarioBody_GetState());
    if (sHammerTimer > 0) {
        sHammerTimer--;
    }
}

bool MarioAttacks_SwingHammer(PlayState* play, Player* player) {
    if (sHammerTimer > 0 || (MarioBody_GetAction() & SM64_ACT_FLAG_SWIMMING)) {
        return false;
    }
    sHammerTimer = HAMMER_FRAMES;
    sAttackAction = 0;
    MarioBody_SetAction(MarioBody_IsAirborne() ? SM64_ACT_JUMP_KICK : SM64_ACT_PUNCHING);
    Player_PlaySfx(player, NA_SE_IT_HAMMER_SWING);
    return true;
}

static void DrawBox(PlayState* play, const Box* box) {
    static const uint8_t kFaces[12][3] = { { 0, 1, 2 }, { 0, 2, 3 }, { 4, 6, 5 }, { 4, 7, 6 }, { 0, 4, 5 }, { 0, 5, 1 },
                                           { 3, 2, 6 }, { 3, 6, 7 }, { 0, 3, 7 }, { 0, 7, 4 }, { 1, 5, 6 }, { 1, 6, 2 } };

    OPEN_DISPS(play->state.gfxCtx);
    gSPVertex(POLY_OPA_DISP++, (uintptr_t)box->vertices, BOX_VERTEX_COUNT, 0);
    for (int32_t face = 0; face < ARRAY_COUNT(kFaces); face++) {
        gSP1Triangle(POLY_OPA_DISP++, kFaces[face][0], kFaces[face][1], kFaces[face][2], 0);
    }
    CLOSE_DISPS(play->state.gfxCtx);
}

void MarioAttacks_Draw(PlayState* play, Player* player) {
    Vec3f hand;

    if (sHammerTimer <= 0 || !MarioBody_GetHand(&hand)) {
        return;
    }
    OPEN_DISPS(play->state.gfxCtx);
    MARIO_SETUP_OPA(play->state.gfxCtx);
    Matrix_Push();
    Matrix_Translate(hand.x, hand.y, hand.z, MTXMODE_NEW);
    Matrix_RotateYS(player->actor.shape.rot.y, MTXMODE_APPLY);
    Matrix_RotateXS((s16)(HAMMER_PITCH_FIRST + (HAMMER_FRAMES - sHammerTimer) * HAMMER_PITCH_STEP), MTXMODE_APPLY);
    gSPMatrix(POLY_OPA_DISP++, MARIO_FINALIZE_MATRIX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    Matrix_Pop();
    gSPTexture(POLY_OPA_DISP++, 0, 0, 0, G_TX_RENDERTILE, G_OFF);
    gSPClearGeometryMode(POLY_OPA_DISP++, G_LIGHTING | G_CULL_BOTH);
    gDPSetCombineMode(POLY_OPA_DISP++, G_CC_SHADE, G_CC_PASS2);
    DrawBox(play, &sHandle);
    DrawBox(play, &sHead);
    gSPSetGeometryMode(POLY_OPA_DISP++, G_LIGHTING | G_CULL_BACK);
    CLOSE_DISPS(play->state.gfxCtx);
}

void MarioAttacks_Reset(void) {
    sHammerTimer = 0;
    sAttackAction = 0;
    sHasConnected = false;
}
