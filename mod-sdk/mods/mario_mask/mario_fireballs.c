#include "mario_fireballs.h"

#include "objects/gameplay_keep/gameplay_keep.h"

#define BALL_MAX 6
#define BALL_GRAVITY 1.5f
#define BALL_FORWARD_SPEED 10.0f
#define BALL_UP_SPEED 7.0f
#define BALL_RESTITUTION 0.78f
#define BALL_FRICTION 0.98f
#define BALL_LIFE 150
#define BALL_BOUNCE_MAX 8
#define BALL_RADIUS 3.0f
#define BALL_WALL_RADIUS 8.0f
#define THROW_FORWARD 18.0f
#define THROW_HEIGHT 16.0f
#define FLOOR_PROBE 20.0f
#define COOLDOWN_FRAMES 8
#define FLAME_SCALE 0.0058f
#define FLAME_FLICKER 0.0009f
#define FLAME_HEIGHT 5.0f
#define ICEFLOE_PARAMS 300

typedef struct FlowerKind {
    uint32_t damageFlags;
    int16_t magicCost;
    uint16_t sfx;
    Color_RGB8 core;
    Color_RGB8 edge;
} FlowerKind;

typedef struct Ball {
    bool isActive;
    MarioFlower flower;
    int16_t life;
    int16_t age;
    uint8_t bounces;
    Vec3f position;
    Vec3f velocity;
    ColliderCylinder collider;
} Ball;

// Costs of the elemental arrows in Majora's Mask.
static const FlowerKind kFlowers[MARIO_FLOWER_COUNT] = {
    [MARIO_FLOWER_FIRE] = { DMG_FIRE_ARROW, 4, NA_SE_PL_MAGIC_FIRE, { 255, 220, 0 }, { 255, 40, 0 } },
    [MARIO_FLOWER_ICE] = { DMG_ICE_ARROW, 4, NA_SE_PL_MAGIC_WIND_NORMAL, { 230, 250, 255 }, { 0, 120, 255 } },
    [MARIO_FLOWER_GOLD] = { DMG_LIGHT_ARROW,
                            8,
                            NA_SE_PL_MAGIC_SOUL_NORMAL,
                            { 255, 255, 190 },
                            { 220, 150, 0 } },
};

static ColliderCylinderInit sColliderInit = { { COL_MATERIAL_NONE, AT_ON | AT_TYPE_PLAYER, AC_NONE, OC1_NONE, OC2_NONE,
                                                COLSHAPE_CYLINDER },
                                              { ELEM_MATERIAL_UNK2,
                                                { DMG_FIRE_ARROW, 0x00, 0x02 },
                                                { 0, 0, 0 },
                                                ATELEM_ON | ATELEM_SFX_NORMAL,
                                                ACELEM_NONE,
                                                OCELEM_NONE },
                                              { 22, 30, -6, { 0, 0, 0 } } };

static Ball sBalls[BALL_MAX];
static int16_t sCooldown;

static Ball* FindFreeBall(void) {
    for (int32_t index = 0; index < BALL_MAX; index++) {
        if (!sBalls[index].isActive) {
            return &sBalls[index];
        }
    }
    return NULL;
}

bool MarioFireballs_Throw(PlayState* play, Player* player, MarioFlower flower) {
    const FlowerKind* kind = &kFlowers[flower];
    const int16_t yaw = player->actor.shape.rot.y;
    Ball* ball = FindFreeBall();

    if (ball == NULL || sCooldown > 0 || !MARIO_CONSUME_MAGIC(play, kind->magicCost)) {
        return false;
    }
    Collider_InitCylinder(play, &ball->collider);
    Collider_SetCylinder(play, &ball->collider, &player->actor, &sColliderInit);
    ball->collider.elem.atDmgInfo.dmgFlags = kind->damageFlags;
    ball->isActive = true;
    ball->flower = flower;
    ball->life = BALL_LIFE;
    ball->age = 0;
    ball->bounces = 0;
    ball->position = player->actor.world.pos;
    ball->position.x += Math_SinS(yaw) * THROW_FORWARD;
    ball->position.y += THROW_HEIGHT;
    ball->position.z += Math_CosS(yaw) * THROW_FORWARD;
    ball->velocity.x = Math_SinS(yaw) * BALL_FORWARD_SPEED;
    ball->velocity.y = BALL_UP_SPEED;
    ball->velocity.z = Math_CosS(yaw) * BALL_FORWARD_SPEED;
    sCooldown = COOLDOWN_FRAMES;
    Player_PlaySfx(player, kind->sfx);
    return true;
}

// The ice floe an ice arrow leaves; its object is only loaded where the game uses it.
static bool FreezeWater(PlayState* play, const Vec3f* previous, const Vec3f* current) {
    WaterBox* waterBox;
    f32 surface;

    if (!WaterBox_GetSurface1(play, &play->colCtx, current->x, current->z, &surface, &waterBox) ||
        previous->y < surface || current->y >= surface) {
        return false;
    }
    return Actor_Spawn(&play->actorCtx, play, ACTOR_BG_ICEFLOE, current->x, surface, current->z, 0, 0, 0,
                       ICEFLOE_PARAMS) != NULL;
}

static bool HitsWall(PlayState* play, Vec3f* previous, Vec3f* current) {
    CollisionPoly* wall = NULL;
    Vec3f hit;
    s32 bgId;

    return BgCheck_EntityLineTest1(&play->colCtx, previous, current, &hit, &wall, true, false, false, true, &bgId);
}

// Probed from above the whole fall, so a fast ball never ends up under the floor.
static void Bounce(PlayState* play, Ball* ball, float previousY) {
    CollisionPoly* floor = NULL;
    Vec3f from = ball->position;

    from.y = fmaxf(previousY, ball->position.y) + FLOOR_PROBE;

    const float height = BgCheck_EntityRaycastFloor1(&play->colCtx, &floor, &from);

    if (floor == NULL || height <= BGCHECK_Y_MIN || ball->position.y > height + BALL_RADIUS) {
        return;
    }
    ball->position.y = height + BALL_RADIUS;
    ball->velocity.y = fabsf(ball->velocity.y) * BALL_RESTITUTION;
    ball->velocity.x *= BALL_FRICTION;
    ball->velocity.z *= BALL_FRICTION;
    ball->bounces++;
}

static void Burst(PlayState* play, Ball* ball) {
    Vec3f still = { 0.0f, 0.0f, 0.0f };

    EffectSsBomb2_SpawnLayered(play, &ball->position, &still, &still, 10, 5);
    ball->isActive = false;
}

static void UpdateBall(PlayState* play, Ball* ball) {
    Vec3f previous = ball->position;

    ball->age++;
    if (ball->collider.base.atFlags & AT_HIT) {
        Burst(play, ball);
        return;
    }
    ball->velocity.y -= BALL_GRAVITY;
    ball->position.x += ball->velocity.x;
    ball->position.y += ball->velocity.y;
    ball->position.z += ball->velocity.z;
    if (ball->flower == MARIO_FLOWER_ICE && FreezeWater(play, &previous, &ball->position)) {
        ball->isActive = false;
        return;
    }
    if (HitsWall(play, &previous, &ball->position)) {
        Burst(play, ball);
        return;
    }
    Bounce(play, ball, previous.y);
    if (ball->bounces > BALL_BOUNCE_MAX || --ball->life <= 0) {
        ball->isActive = false;
        return;
    }
    ball->collider.dim.pos.x = (s16)ball->position.x;
    ball->collider.dim.pos.y = (s16)ball->position.y;
    ball->collider.dim.pos.z = (s16)ball->position.z;
    CollisionCheck_SetAT(play, &play->colChkCtx, &ball->collider.base);
}

void MarioFireballs_Update(PlayState* play) {
    if (sCooldown > 0) {
        sCooldown--;
    }
    for (int32_t index = 0; index < BALL_MAX; index++) {
        if (sBalls[index].isActive) {
            UpdateBall(play, &sBalls[index]);
        }
    }
}

static void DrawBall(PlayState* play, const Ball* ball) {
    const FlowerKind* kind = &kFlowers[ball->flower];
    const float scale = FLAME_SCALE + Math_SinS((s16)(ball->age * 0x1500)) * FLAME_FLICKER;

    OPEN_DISPS(play->state.gfxCtx);
    Matrix_Translate(ball->position.x, ball->position.y + FLAME_HEIGHT, ball->position.z, MTXMODE_NEW);
    Matrix_RotateYS((s16)(Camera_GetCamDirYaw(GET_ACTIVE_CAM(play)) + 0x8000), MTXMODE_APPLY);
    Matrix_Scale(scale, scale, scale, MTXMODE_APPLY);
    gSPMatrix(POLY_XLU_DISP++, MARIO_FINALIZE_MATRIX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
    gDPSetEnvColor(POLY_XLU_DISP++, kind->edge.r, kind->edge.g, kind->edge.b, 0);
    gDPSetPrimColor(POLY_XLU_DISP++, 0, 0x80, kind->core.r, kind->core.g, kind->core.b, 255);
    gSPSegment(POLY_XLU_DISP++, 0x08,
               (uintptr_t)Gfx_TwoTexScroll(play->state.gfxCtx, 0, 0, 0, 0x20, 0x40, 1, 0, (ball->age * -0x14) & 0x1FF,
                                           0x20, 0x80));
    gSPDisplayList(POLY_XLU_DISP++, (Gfx*)gEffFire1DL);
    CLOSE_DISPS(play->state.gfxCtx);
}

void MarioFireballs_Draw(PlayState* play) {
    Gfx_SetupDL25_Xlu(play->state.gfxCtx);
    Matrix_Push();
    for (int32_t index = 0; index < BALL_MAX; index++) {
        if (sBalls[index].isActive) {
            DrawBall(play, &sBalls[index]);
        }
    }
    Matrix_Pop();
}

void MarioFireballs_Reset(void) {
    for (int32_t index = 0; index < BALL_MAX; index++) {
        sBalls[index].isActive = false;
    }
}
