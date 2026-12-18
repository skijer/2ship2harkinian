#include "mario_shell.h"

#include "libsm64/libsm64.h"
#include "mario_body.h"
#include "mario_models.h"
#include "mario_world.h"

#define SHELL_SCALE (1.0f / MARIO_WORLD_SCALE)
#define SWIM_FORWARD 22.0f
#define SWIM_HEIGHT 8.0f

static ColliderCylinderInit sColliderInit = { { COL_MATERIAL_NONE, AT_ON | AT_TYPE_PLAYER, AC_NONE, OC1_NONE, OC2_NONE,
                                                COLSHAPE_CYLINDER },
                                              { ELEM_MATERIAL_UNK2,
                                                { DMG_GORON_PUNCH, 0x00, 0x02 },
                                                { 0, 0, 0 },
                                                ATELEM_ON | ATELEM_SFX_NORMAL,
                                                ACELEM_NONE,
                                                OCELEM_NONE },
                                              { 34, 24, 0, { 0, 0, 0 } } };

static ColliderCylinder sCollider;

static bool IsRiding(void) {
    return (MarioBody_GetAction() & SM64_ACT_FLAG_RIDING_SHELL) != 0;
}

static bool IsSwimming(void) {
    return MarioBody_GetAction() == SM64_ACT_WATER_SHELL_SWIMMING;
}

bool MarioShell_Toggle(PlayState* play, Player* player) {
    const bool isInWater = (MarioBody_GetAction() & SM64_ACT_FLAG_SWIMMING) != 0;

    if (!MarioBody_IsDriven()) {
        return false;
    }
    if (IsRiding()) {
        MarioBody_SetAction(SM64_ACT_FREEFALL);
        return true;
    }
    if (IsSwimming()) {
        MarioBody_SetAction(SM64_ACT_WATER_IDLE);
        return true;
    }
    if (isInWater) {
        MarioBody_SetAction(SM64_ACT_WATER_SHELL_SWIMMING);
        return true;
    }
    Collider_InitCylinder(play, &sCollider);
    Collider_SetCylinder(play, &sCollider, &player->actor, &sColliderInit);
    MarioBody_SetAction(MarioBody_IsAirborne() ? SM64_ACT_RIDING_SHELL_FALL : SM64_ACT_RIDING_SHELL_GROUND);
    return true;
}

void MarioShell_Update(PlayState* play, Player* player) {
    if (!IsRiding() || !MarioBody_IsDriven()) {
        return;
    }
    Collider_UpdateCylinder(&player->actor, &sCollider);
    CollisionCheck_SetAT(play, &play->colChkCtx, &sCollider.base);
}

void MarioShell_Draw(PlayState* play, Player* player) {
    const bool isSwimming = IsSwimming();

    if (!MarioBody_IsDriven() || (!isSwimming && !IsRiding())) {
        return;
    }
    Matrix_Push();
    Matrix_Translate(player->actor.world.pos.x, player->actor.world.pos.y, player->actor.world.pos.z, MTXMODE_NEW);
    Matrix_RotateYS(player->actor.shape.rot.y, MTXMODE_APPLY);
    if (isSwimming) {
        Matrix_Translate(0.0f, SWIM_HEIGHT, SWIM_FORWARD, MTXMODE_APPLY);
    }
    Matrix_Scale(SHELL_SCALE, SHELL_SCALE, SHELL_SCALE, MTXMODE_APPLY);
    MarioModels_Draw(play, MARIO_MODEL_SHELL);
    Matrix_Pop();
}
