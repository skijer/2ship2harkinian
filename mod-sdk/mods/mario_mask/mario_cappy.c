#include "mario_cappy.h"

#include <math.h>

#include "libsm64/libsm64.h"
#include "mario_body.h"
#include "mario_models.h"
#include "mario_world.h"

#define OUT_SPEED 12.0f
#define OUT_FRAMES 12
#define DIVE_SPEED_SCALE 1.3f
#define DIVE_FALL_SPEED -6.0f
#define DIVE_GRAVITY 1.2f
// A long hover, so there is time to run up and jump on it.
#define HOVER_FRAMES 60
#define RETURN_SPEED 30.0f
#define CATCH_DISTANCE 26.0f
#define BOUNCE_RADIUS 46.0f
#define BOUNCE_BELOW -54.0f
#define BOUNCE_ABOVE 66.0f
#define BOUNCE_ARM_FRAMES 5
#define HOMING_RANGE 220.0f
#define HOMING_RATE 0.12f
#define THROW_FORWARD 18.0f
#define HAND_HEIGHT 24.0f
#define FLOOR_PROBE 60.0f
#define FLOOR_CLEARANCE 10.0f
#define SPIN_PER_FRAME 0x800

typedef enum CappyPhase { CAPPY_WORN, CAPPY_OUT, CAPPY_HOVER, CAPPY_RETURN } CappyPhase;

typedef struct Cappy {
    CappyPhase phase;
    bool isDive;
    bool hasBounced;
    int16_t timer;
    int16_t age;
    Vec3f position;
    Vec3f velocity;
    Actor* target;
    ColliderCylinder collider;
} Cappy;

static ColliderCylinderInit sColliderInit = { { COL_MATERIAL_NONE, AT_ON | AT_TYPE_PLAYER, AC_NONE, OC1_NONE, OC2_NONE,
                                                COLSHAPE_CYLINDER },
                                              { ELEM_MATERIAL_UNK2,
                                                { DMG_NORMAL_ARROW | DMG_ZORA_BOOMERANG, 0x00, 0x02 },
                                                { 0, 0, 0 },
                                                ATELEM_ON | ATELEM_SFX_NORMAL,
                                                ACELEM_NONE,
                                                OCELEM_NONE },
                                              { 18, 28, -12, { 0, 0, 0 } } };

static Cappy sCappy;

static Actor* FindTarget(PlayState* play, const Vec3f* from) {
    Actor* nearest = NULL;
    float nearestDistance = HOMING_RANGE;

    for (Actor* actor = play->actorCtx.actorLists[ACTORCAT_ENEMY].first; actor != NULL; actor = actor->next) {
        const float distance = hypotf(actor->world.pos.x - from->x, actor->world.pos.z - from->z);

        if (actor->update != NULL && distance < nearestDistance) {
            nearestDistance = distance;
            nearest = actor;
        }
    }
    return nearest;
}

bool MarioCappy_Throw(PlayState* play, Player* player) {
    const int16_t yaw = player->actor.shape.rot.y;

    if (sCappy.phase != CAPPY_WORN || !MarioBody_IsDriven()) {
        return false;
    }
    Collider_InitCylinder(play, &sCappy.collider);
    Collider_SetCylinder(play, &sCappy.collider, &player->actor, &sColliderInit);
    sCappy.phase = CAPPY_OUT;
    sCappy.isDive = MarioBody_IsAirborne();
    sCappy.hasBounced = false;
    sCappy.timer = OUT_FRAMES;
    sCappy.age = 0;

    const float speed = sCappy.isDive ? OUT_SPEED * DIVE_SPEED_SCALE : OUT_SPEED;

    sCappy.position = player->actor.world.pos;
    sCappy.position.x += Math_SinS(yaw) * THROW_FORWARD;
    sCappy.position.y += HAND_HEIGHT;
    sCappy.position.z += Math_CosS(yaw) * THROW_FORWARD;
    sCappy.velocity.x = Math_SinS(yaw) * speed;
    sCappy.velocity.y = sCappy.isDive ? DIVE_FALL_SPEED : 0.0f;
    sCappy.velocity.z = Math_CosS(yaw) * speed;
    sCappy.target = FindTarget(play, &player->actor.world.pos);
    Player_PlaySfx(player, NA_SE_IT_SWORD_SWING);
    return true;
}

// The target may have been freed since the throw, so it is only trusted while the enemy list still holds it.
static bool IsTargetAlive(PlayState* play) {
    for (Actor* actor = play->actorCtx.actorLists[ACTORCAT_ENEMY].first; actor != NULL; actor = actor->next) {
        if (actor == sCappy.target) {
            return actor->update != NULL;
        }
    }
    return false;
}

static void HomeOnTarget(PlayState* play) {
    if (sCappy.target == NULL || !IsTargetAlive(play)) {
        sCappy.target = NULL;
        return;
    }

    const Vec3f* goal = &sCappy.target->focus.pos;
    const Vec3f to = { goal->x - sCappy.position.x, goal->y - sCappy.position.y, goal->z - sCappy.position.z };
    const float distance = sqrtf(SQ(to.x) + SQ(to.y) + SQ(to.z));

    if (distance < 1.0f) {
        return;
    }
    sCappy.velocity.x += (to.x / distance * OUT_SPEED - sCappy.velocity.x) * HOMING_RATE;
    sCappy.velocity.y += (to.y / distance * OUT_SPEED - sCappy.velocity.y) * HOMING_RATE;
    sCappy.velocity.z += (to.z / distance * OUT_SPEED - sCappy.velocity.z) * HOMING_RATE;
}

// The cap jump: whatever Mario is doing, touching the cap once launches him.
static bool TryBounce(const Vec3f* mario) {
    const float above = mario->y - sCappy.position.y;

    if (sCappy.hasBounced || sCappy.age < BOUNCE_ARM_FRAMES || !MarioBody_IsDriven() || above < BOUNCE_BELOW ||
        above > BOUNCE_ABOVE || hypotf(mario->x - sCappy.position.x, mario->z - sCappy.position.z) > BOUNCE_RADIUS) {
        return false;
    }
    MarioBody_SetAction(SM64_ACT_CAP_BOUNCE);
    sCappy.hasBounced = true;
    sCappy.phase = CAPPY_RETURN;
    return true;
}

static void StayAboveFloor(PlayState* play) {
    CollisionPoly* floor = NULL;
    Vec3f from = sCappy.position;

    from.y += FLOOR_PROBE;

    const float height = BgCheck_EntityRaycastFloor1(&play->colCtx, &floor, &from);

    if (floor != NULL && height > BGCHECK_Y_MIN && sCappy.position.y < height + FLOOR_CLEARANCE) {
        sCappy.position.y = height + FLOOR_CLEARANCE;
        sCappy.velocity.y = 0.0f;
    }
}

static void Move(void) {
    sCappy.position.x += sCappy.velocity.x;
    sCappy.position.y += sCappy.velocity.y;
    sCappy.position.z += sCappy.velocity.z;
}

static void FlyOut(PlayState* play) {
    if (sCappy.isDive) {
        sCappy.velocity.y -= DIVE_GRAVITY;
    }
    HomeOnTarget(play);
    Move();
    StayAboveFloor(play);
    if (--sCappy.timer <= 0) {
        sCappy.phase = CAPPY_HOVER;
        sCappy.timer = HOVER_FRAMES;
    }
}

static void Hover(PlayState* play) {
    sCappy.velocity.x *= 0.85f;
    sCappy.velocity.y *= 0.6f;
    sCappy.velocity.z *= 0.85f;
    Move();
    StayAboveFloor(play);
    if (--sCappy.timer <= 0) {
        sCappy.phase = CAPPY_RETURN;
    }
}

static void FlyBack(const Vec3f* mario) {
    const Vec3f to = { mario->x - sCappy.position.x, mario->y + HAND_HEIGHT - sCappy.position.y,
                       mario->z - sCappy.position.z };
    const float distance = sqrtf(SQ(to.x) + SQ(to.y) + SQ(to.z));

    if (distance < CATCH_DISTANCE) {
        MarioCappy_Reset();
        return;
    }
    sCappy.position.x += to.x / distance * RETURN_SPEED;
    sCappy.position.y += to.y / distance * RETURN_SPEED;
    sCappy.position.z += to.z / distance * RETURN_SPEED;
}

void MarioCappy_Update(PlayState* play, Player* player) {
    const Vec3f* mario = &player->actor.world.pos;

    if (sCappy.phase == CAPPY_WORN) {
        return;
    }
    sCappy.age++;
    MarioBody_WearCap(false);
    switch (sCappy.phase) {
        case CAPPY_OUT:
            FlyOut(play);
            TryBounce(mario);
            break;
        case CAPPY_HOVER:
            Hover(play);
            TryBounce(mario);
            break;
        case CAPPY_RETURN:
            FlyBack(mario);
            break;
        default:
            MarioCappy_Reset();
            break;
    }
    if (sCappy.phase == CAPPY_WORN) {
        return;
    }
    sCappy.collider.dim.pos.x = (s16)sCappy.position.x;
    sCappy.collider.dim.pos.y = (s16)sCappy.position.y;
    sCappy.collider.dim.pos.z = (s16)sCappy.position.z;
    CollisionCheck_SetAT(play, &play->colChkCtx, &sCappy.collider.base);
}

void MarioCappy_Draw(PlayState* play) {
    if (sCappy.phase == CAPPY_WORN) {
        return;
    }
    Matrix_Push();
    Matrix_Translate(sCappy.position.x, sCappy.position.y, sCappy.position.z, MTXMODE_NEW);
    Matrix_RotateYS((s16)(sCappy.age * SPIN_PER_FRAME), MTXMODE_APPLY);
    Matrix_Scale(MARIO_CAP_SCALE, MARIO_CAP_SCALE, MARIO_CAP_SCALE, MTXMODE_APPLY);
    MarioModels_Draw(play, MARIO_MODEL_CAP);
    Matrix_Pop();
}

void MarioCappy_Reset(void) {
    if (sCappy.phase != CAPPY_WORN) {
        MarioBody_WearCap(true);
    }
    sCappy.phase = CAPPY_WORN;
    sCappy.target = NULL;
}
